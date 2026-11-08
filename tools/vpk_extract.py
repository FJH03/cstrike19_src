"""Minimal VPK v2 reader: list / extract entries.

Usage (from repo root):
    python tools/vpk_extract.py <dir.vpk> list <substring>
    python tools/vpk_extract.py <dir.vpk> extract <exact path|substring> <out dir>

Extracted files keep their in-VPK relative path, so extracting into
`extra-pak/csgo` reproduces the game layout directly.
"""
import os
import struct
import sys


def read_tree(dir_vpk):
    with open(dir_vpk, 'rb') as f:
        magic, version, tree_size, data_size, md5_size, other_md5, sig_size = struct.unpack('<7I', f.read(28))
        if magic != 0x55AA1234:
            raise ValueError('not a VPK: %08X' % magic)
        if version != 2:
            raise ValueError('unsupported VPK version %d' % version)
        tree = f.read(tree_size)
        data_start = 28 + tree_size
    entries = {}
    pos = 0
    n = len(tree)

    def cstr(p):
        end = tree.index(b'\x00', p)
        return tree[p:end].decode('utf-8', 'replace'), end + 1

    ext, pos = cstr(pos)
    while ext:
        path, pos = cstr(pos)
        while path:
            while True:
                name, pos = cstr(pos)
                if not name:
                    break
                crc, preload, archive, offset, length, term = struct.unpack('<IHHIIH', tree[pos:pos + 18])
                pos += 18
                if term != 0xFFFF:
                    raise ValueError('bad entry terminator at %d' % pos)
                preload_data = tree[pos:pos + preload] if preload else b''
                pos += preload
                entries[(path + '/' + name + '.' + ext).lstrip('/')] = dict(
                    archive=archive, offset=offset, length=length,
                    preload=preload_data, data_start=data_start)
            path, pos = cstr(pos)
        ext, pos = cstr(pos)
    return entries, version


def archive_path(dir_vpk, archive):
    """pak01_dir.vpk -> pak01_001.vpk, platform_pak01_dir.vpk -> platform_pak01_001.vpk."""
    name = os.path.basename(dir_vpk)
    prefix = name[: -len('_dir.vpk')] + '_' if name.endswith('_dir.vpk') else 'pak01_'
    return os.path.join(os.path.dirname(dir_vpk), '%s%03d.vpk' % (prefix, archive))


def extract(dir_vpk, entry):
    base = os.path.dirname(dir_vpk)
    if entry['archive'] == 0x7FFF:
        with open(dir_vpk, 'rb') as f:
            f.seek(entry['data_start'] + entry['offset'])
            data = f.read(entry['length'])
    else:
        with open(archive_path(dir_vpk, entry['archive']), 'rb') as f:
            f.seek(entry['offset'])
            data = f.read(entry['length'])
    return entry['preload'] + data


if __name__ == '__main__':
    if len(sys.argv) < 4:
        raise SystemExit(__doc__)
    vpk_path, mode = sys.argv[1], sys.argv[2]
    entries, version = read_tree(vpk_path)
    print('vpk v%d entries=%d' % (version, len(entries)))
    if mode == 'list':
        pattern = sys.argv[3].lower()
        for key in sorted(entries):
            if pattern in key.lower():
                print('%-90s %d' % (key, entries[key]['length']))
    elif mode == 'extract':
        pattern, out_root = sys.argv[3], sys.argv[4]
        hits = [k for k in sorted(entries) if k.lower() == pattern.lower()]
        if not hits:
            hits = [k for k in sorted(entries) if pattern.lower() in k.lower()]
        for key in hits:
            data = extract(vpk_path, entries[key])
            dst = os.path.join(out_root, *key.split('/'))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with open(dst, 'wb') as f:
                f.write(data)
            print('-> %s (%d bytes)' % (dst, len(data)))
    else:
        raise SystemExit('unknown mode: ' + mode)
