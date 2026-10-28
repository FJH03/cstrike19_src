"""Fix graffiti grades in the verified offline Steam backend.

Usage: python tools/fix_offline_graffiti_rarity.py <offline_steam_x64.dll>
Apply fix_offline_stattrak.py first. Official game/Steam DLLs are unsupported.
"""
import argparse
import hashlib
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode = True
from fix_offline_stattrak import offset_for_rva

SOURCE_SHA256 = '02abb05d82663705a92742b1253c27f675e3fa45f9e19ea154d91c0ff73168b9'
FIXED_SHA256 = '4863e7e9ef3a82ff57eb1a2a810ff48332bfd9600a4461c7053e768cc440d2a2'

# Build-730 items_game.txt SHA256:
# cc6884309ab53b01e7fa5bd7a2fee3dc985a14277105af7c7a22d444c4437936
# All 205 graffiti kits, including tournament sprays. Sorted disjoint ranges
# are (first kit, last kit, schema rarity), packed as uint16/uint16/uint8.
KIT_RANGES = (
    (1653, 1653, 5), (1654, 1654, 3), (1655, 1655, 5), (1656, 1656, 3),
    (1657, 1657, 4), (1658, 1658, 3), (1659, 1661, 4), (1662, 1663, 3),
    (1664, 1664, 5), (1665, 1666, 3), (1667, 1668, 4), (1669, 1672, 3),
    (1673, 1673, 4), (1674, 1674, 5), (1675, 1675, 4), (1676, 1676, 3),
    (1677, 1677, 4), (1678, 1679, 5), (1680, 1680, 4), (1681, 1683, 3),
    (1684, 1685, 4), (1686, 1688, 3), (1697, 1737, 1), (1806, 1822, 3),
    (2131, 2147, 3), (2418, 2419, 4), (2420, 2420, 5), (2421, 2421, 4),
    (2422, 2423, 3), (2424, 2425, 5), (2426, 2426, 4), (2427, 2428, 3),
    (2429, 2430, 4), (2431, 2435, 3), (2536, 2560, 3), (2939, 2939, 3),
    (3055, 3079, 3), (3560, 3584, 3),
)

# Normalizer RVA 0x3050 loads a definition's base grade (1 for both spray
# definitions) and overwrites the saved grade. Hook its common tail after
# its special weapon/StatTrak paths. Replay quality normalization, override
# BL only for definitions 1348/1349 and a known kit, then replay the rarity
# store and return to the original register-restoring epilogue at 0x3177.
# RAX/AL, the stack and nonvolatile registers retain their original behavior.
# The payload occupies verified zero padding at the end of .text. Extend
# VirtualSize within its existing RawSize; no section or file is enlarged.
HOOK_RVA = 0x316F
PAYLOAD_RVA = 0x1B4C0
ORIGINAL = bytes.fromhex('41 88 70 11 41 88 58 12')
HOOK = bytes.fromhex('e9 4c 83 01 00 90 90 90')
CODE = bytes.fromhex(
    '41 88 70 11 41 81 fb 44 05 00 00 74 09 41 81 fb 45 05 00 00 '
    '75 30 45 8b 48 0c 48 8d 15 2e 00 00 00 b9 26 00 00 00 '
    '44 0f b7 12 45 3b ca 72 17 44 0f b7 52 02 45 3b ca 76 0a '
    '48 83 c2 05 ff c9 75 e5 eb 03 8a 5a 04 41 88 58 12 e9 68 7c fe ff'
)
PAYLOAD = CODE + b''.join(struct.pack('<HHB', *entry) for entry in KIT_RANGES)


def fix(path):
    previous = path.read_bytes()
    digest = hashlib.sha256(previous).hexdigest()
    if digest == FIXED_SHA256:
        print('Already fixed:', path)
        return
    if digest != SOURCE_SHA256:
        raise ValueError('Unsupported backend binary; use the verified StatTrak-fixed version')
    data = bytearray(previous)
    hook = offset_for_rva(data, HOOK_RVA)
    # The old VirtualSize ends before this padding; locate it through the
    # exact supported PE header instead of offset_for_rva's mapped-data check.
    section = 0x1F8
    virtual_size, virtual_address, raw_size, raw_address = struct.unpack_from('<IIII', data, section + 8)
    if (data[section:section + 8] != b'.text\0\0\0'
            or (virtual_size, virtual_address, raw_size) != (0x1A4BE, 0x1000, 0x1A600)):
        raise ValueError('Unexpected .text section')
    payload = raw_address + PAYLOAD_RVA - virtual_address
    if (data[hook:hook + len(ORIGINAL)] != ORIGINAL
            or data[payload:payload + len(PAYLOAD)] != bytes(len(PAYLOAD))
            or PAYLOAD_RVA + len(PAYLOAD) > virtual_address + raw_size):
        raise ValueError('Unexpected hook bytes or occupied code padding')
    struct.pack_into('<I', data, section + 8, raw_size)
    data[hook:hook + len(HOOK)] = HOOK
    data[payload:payload + len(PAYLOAD)] = PAYLOAD
    if hashlib.sha256(data).hexdigest() != FIXED_SHA256:
        raise ValueError('Patched backend failed full-file verification')
    if path.read_bytes() != previous:
        raise RuntimeError('Backend changed during patching')
    path.write_bytes(data)
    if hashlib.sha256(path.read_bytes()).hexdigest() != FIXED_SHA256:
        raise OSError('Written backend failed verification')
    print('Fixed:', path, 'SHA256:', FIXED_SHA256)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('backend', type=Path)
    fix(parser.parse_args().backend)
