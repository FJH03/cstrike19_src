"""Inspect, validate and disassemble Source VCS v5/v6 files (local inputs only)."""

import argparse
import bz2
import ctypes
import hashlib
import json
import lzma
import struct
from pathlib import Path


class VCS:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        fields = struct.unpack_from('<7I', self.data)
        names = ('version', 'total_combos', 'dynamic_combos', 'flags',
                 'centroid_mask', 'static_records', 'source_crc')
        self.header = dict(zip(names, fields))
        if fields[0] not in (5, 6) or not fields[2] or not fields[5]:
            raise ValueError('unsupported or invalid VCS header')
        count = fields[5]
        self.records = [struct.unpack_from('<2I', self.data, 28 + i * 8)
                        for i in range(count)]
        self.aliases = {}
        if fields[0] == 6:
            pos = 28 + count * 8
            aliases, = struct.unpack_from('<I', self.data, pos)
            for i in range(aliases):
                key, value = struct.unpack_from('<2I', self.data, pos + 4 + i * 8)
                if key in self.aliases:
                    raise ValueError('duplicate alias')
                self.aliases[key] = value
        self.offsets = dict(self.records[:-1])
        previous = -1
        for _, offset in self.records:
            if not previous <= offset <= len(self.data):
                raise ValueError('invalid static combo offsets')
            previous = offset
        for target in self.aliases.values():
            if target not in self.offsets:
                raise ValueError('alias references missing static combo')

    def shaders(self, static_id):
        canonical = self.aliases.get(static_id, static_id)
        pos = self.offsets[canonical]
        while True:
            block_size, = struct.unpack_from('<I', self.data, pos)
            pos += 4
            if block_size == 0xffffffff:
                return
            kind, size = block_size & 0xc0000000, block_size & 0x3fffffff
            block = self.data[pos:pos + size]
            if len(block) != size:
                raise ValueError('truncated compressed block')
            pos += size
            if kind == 0:
                unpacked = bz2.decompress(block)
            elif kind == 0x80000000:
                unpacked = block
            elif kind == 0x40000000:
                magic, actual, compressed = struct.unpack_from('<4s2I', block)
                if magic != b'LZMA' or len(block) != 17 + compressed:
                    raise ValueError('invalid Source LZMA header')
                alone = block[12:17] + struct.pack('<Q', actual) + block[17:]
                unpacked = lzma.LZMADecompressor(format=lzma.FORMAT_ALONE).decompress(alone)
                if len(unpacked) != actual:
                    raise ValueError('incorrect LZMA output size')
            else:
                raise ValueError('unknown compression type')
            cursor = 0
            while cursor < len(unpacked):
                combo, length = struct.unpack_from('<2I', unpacked, cursor)
                cursor += 8
                code = unpacked[cursor:cursor + length]
                cursor += length
                if len(code) != length or length < 8 or length % 4:
                    raise ValueError('invalid shader bytecode length')
                dynamic = combo if self.header['version'] == 6 else combo - canonical * self.header['dynamic_combos']
                if not 0 <= dynamic < self.header['dynamic_combos']:
                    raise ValueError('dynamic combo out of range')
                yield dynamic, code

    def verify(self):
        total = 0
        for static, _ in self.records[:-1]:
            seen = set()
            for dynamic, code in self.shaders(static):
                if dynamic in seen or code[-4:] != b'\xff\xff\x00\x00':
                    raise ValueError('duplicate combo or missing bytecode END')
                seen.add(dynamic)
                total += 1
        return total


def disassemble(code):
    compiler = ctypes.WinDLL('d3dcompiler_47.dll')
    fn = compiler.D3DDisassemble
    fn.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_uint,
                   ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p)]
    fn.restype = ctypes.c_long
    blob = ctypes.c_void_p()
    result = fn(code, len(code), 0, None, ctypes.byref(blob))
    if result < 0:
        raise RuntimeError('D3DDisassemble failed: %08x' % (result & 0xffffffff))
    vtable = ctypes.cast(blob, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
    pointer = ctypes.WINFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)(vtable[3])
    size = ctypes.WINFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p)(vtable[4])
    release = ctypes.WINFUNCTYPE(ctypes.c_ulong, ctypes.c_void_p)(vtable[2])
    try:
        return ctypes.string_at(pointer(blob), size(blob)).rstrip(b'\0').decode('ascii')
    finally:
        release(blob)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('file')
    parser.add_argument('--static', type=int)
    parser.add_argument('--dynamic', type=int)
    parser.add_argument('--disassemble', action='store_true')
    parser.add_argument('--verify', action='store_true')
    parser.add_argument('--compare-layout', metavar='BASELINE',
                        help='require the same combo ranges and legal static IDs as a baseline VCS')
    args = parser.parse_args()
    vcs = VCS(args.file)
    info = dict(vcs.header, aliases=len(vcs.aliases),
                sha256=hashlib.sha256(vcs.data).hexdigest())
    if args.compare_layout:
        baseline = VCS(args.compare_layout)
        for field in ('total_combos', 'dynamic_combos', 'flags', 'centroid_mask'):
            if vcs.header[field] != baseline.header[field]:
                raise ValueError('combo layout differs: ' + field)
        actual_ids = set(vcs.offsets) | set(vcs.aliases)
        baseline_ids = set(baseline.offsets) | set(baseline.aliases)
        if actual_ids != baseline_ids:
            raise ValueError('legal static IDs differ: missing=%d extra=%d' % (
                len(baseline_ids - actual_ids), len(actual_ids - baseline_ids)))
        actual_dynamic = {static: frozenset(dynamic for dynamic, _ in vcs.shaders(static))
                          for static in vcs.offsets}
        baseline_dynamic = {static: frozenset(dynamic for dynamic, _ in baseline.shaders(static))
                            for static in baseline.offsets}
        dynamic_total = 0
        for static in sorted(actual_ids):
            actual = actual_dynamic[vcs.aliases.get(static, static)]
            expected = baseline_dynamic[baseline.aliases.get(static, static)]
            if actual != expected:
                raise ValueError('legal dynamic IDs differ at static %d: missing=%d extra=%d' % (
                    static, len(expected - actual), len(actual - expected)))
            dynamic_total += len(actual)
        info['matching_legal_static_ids'] = len(actual_ids)
        info['matching_legal_dynamic_combos'] = dynamic_total
    if args.verify:
        info['verified_bytecodes'] = vcs.verify()
    print(json.dumps(info, indent=2))
    if args.disassemble:
        static = args.static if args.static is not None else vcs.records[0][0]
        for dynamic, code in vcs.shaders(static):
            if args.dynamic is None or dynamic == args.dynamic:
                print('static=%d dynamic=%d' % (static, dynamic))
                print(disassemble(code))
                break
        else:
            raise ValueError('requested combo is skipped')


if __name__ == '__main__':
    main()
