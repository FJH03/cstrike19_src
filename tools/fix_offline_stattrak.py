"""Remove synthetic StatTrak initialization from the local reference backend.

Usage: python tools/fix_offline_stattrak.py <offline_steam_x64.dll>
Only the verified third-party backend is supported; official game DLLs are untouched.
"""
import argparse
import hashlib
from pathlib import Path
import struct

SOURCE_SHA256 = '250295d493078449c0315a00c136cd9e59ef3786c8e074e6d23775d7b18e1e0e'
# Reference offline_steam_x64.dll, not the official Steam/game binaries.
# 0x3190: helper assigns a synthetic count when the stored count is zero.
# 0xe1ed: inlined copy in inventory loading; skip only that assignment block.
PATCHES = ((0x3190, bytes.fromhex('80 79 11 09'), bytes.fromhex('c3 90 90 90')),
           (0xe1ed, bytes.fromhex('75 32'), bytes.fromhex('eb 32')))


def offset_for_rva(data, rva):
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    if data[pe:pe + 4] != b'PE\0\0':
        raise ValueError('Not a PE binary')
    count = struct.unpack_from('<H', data, pe + 6)[0]
    table = pe + 24 + struct.unpack_from('<H', data, pe + 20)[0]
    for i in range(count):
        virtual_size, virtual_address, raw_size, raw_address = struct.unpack_from('<IIII', data, table + 40 * i + 8)
        if virtual_address <= rva < virtual_address + min(virtual_size, raw_size):
            return raw_address + rva - virtual_address
    raise ValueError(f'RVA not backed by file data: {rva:x}')


def fix(path):
    previous = path.read_bytes()
    # The later graffiti patch retains both StatTrak changes unchanged.
    if hashlib.sha256(previous).hexdigest() == '4863e7e9ef3a82ff57eb1a2a810ff48332bfd9600a4461c7053e768cc440d2a2':
        print('Already fixed:', path)
        return
    data = bytearray(previous)
    changes = [(offset_for_rva(data, rva), old, new) for rva, old, new in PATCHES]
    if all(data[offset:offset + len(new)] == new for offset, old, new in changes):
        # Verify all remaining bytes too, so a different binary cannot pass.
        restored = bytearray(data)
        for offset, old, new in changes:
            restored[offset:offset + len(old)] = old
        if hashlib.sha256(restored).hexdigest() != SOURCE_SHA256:
            raise ValueError('Unsupported backend binary')
        print('Already fixed:', path)
        return
    if hashlib.sha256(data).hexdigest() != SOURCE_SHA256:
        raise ValueError('Unsupported backend binary')
    for offset, old, new in changes:
        if data[offset:offset + len(old)] != old:
            raise ValueError(f'Unexpected bytes at file offset {offset:x}')
        data[offset:offset + len(new)] = new
    if path.read_bytes() != previous:
        raise RuntimeError('Backend changed during patching')
    path.write_bytes(data)
    print('Fixed:', path, 'SHA256:', hashlib.sha256(data).hexdigest())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('backend', type=Path)
    fix(parser.parse_args().backend)
