#!/usr/bin/env python3
"""Inspect or rename Source v49 MDL material strings without decompiling.

New strings are appended; only their index fields and studiohdr_t.length change.
The model checksum, geometry, animation, skin indices and sidecar files stay intact.
Write to a separate output and archive the original before deploying the result.
"""

import argparse
import hashlib
import json
import struct
from pathlib import Path


def i32(data, offset):
    if offset < 0 or offset + 4 > len(data):
        raise ValueError(f"integer outside MDL: {offset}")
    return struct.unpack_from("<i", data, offset)[0]


def string_at(data, offset):
    if not 0 <= offset < len(data):
        raise ValueError(f"string outside MDL: {offset}")
    end = data.find(b"\0", offset, min(len(data), offset + 4096))
    if end < 0:
        raise ValueError(f"unterminated MDL string: {offset}")
    return bytes(data[offset:end]).decode("ascii")


def inspect(data):
    if len(data) < 220 or data[:4] != b"IDST" or i32(data, 4) != 49:
        raise ValueError("expected an IDST version 49 MDL")
    if i32(data, 76) != len(data):
        raise ValueError("header length differs from file size; refusing to guess")
    result = {
        "version": 49,
        "length": len(data),
        "checksum": struct.unpack_from("<I", data, 8)[0],
        "sha256": hashlib.sha256(data).hexdigest(),
        "materials": [],
        "search_paths": [],
    }
    for key, count_offset, table_offset, stride, relative in (
        ("materials", 204, 208, 64, True),
        ("search_paths", 212, 216, 4, False),
    ):
        count, table = i32(data, count_offset), i32(data, table_offset)
        if count < 0 or count > 4096 or (count and (table < 220 or table + count * stride > len(data))):
            raise ValueError(f"invalid {key} table")
        for index in range(count):
            field = table + index * stride
            target = i32(data, field) + (field if relative else 0)
            result[key].append({
                "index": index, "field_offset": field,
                "string_offset": target, "value": string_at(data, target),
            })
    return result


def mappings(values):
    result = {}
    for value in values:
        old, separator, new = value.partition("=")
        if not separator or not old or not new or "\0" in new:
            raise ValueError("mappings must be nonempty OLD=NEW ASCII strings")
        new.encode("ascii")
        if old in result:
            raise ValueError(f"duplicate mapping: {old}")
        result[old] = new
    return result


def patch(original, material_names, search_paths):
    before = inspect(original)
    data = bytearray(original)
    fields = {76}
    changes = []
    for key, replacements, relative in (
        ("materials", material_names, True),
        ("search_paths", search_paths, False),
    ):
        found = set()
        for entry in before[key]:
            old = entry["value"]
            if old not in replacements:
                continue
            found.add(old)
            new = replacements[old]
            if new == old:
                raise ValueError(f"mapping does not change {old}")
            # No existing bytes move. Padding keeps the appended area aligned.
            data.extend(b"\0" * (-len(data) % 4))
            target = len(data)
            data.extend(new.encode("ascii") + b"\0")
            field = entry["field_offset"]
            struct.pack_into("<i", data, field, target - (field if relative else 0))
            fields.add(field)
            changes.append({"table": key, "index": entry["index"],
                            "field_offset": field, "old": old, "new": new,
                            "new_string_offset": target})
        missing = set(replacements) - found
        if missing:
            raise ValueError(f"{key} mapping not found in MDL: {sorted(missing)}")
    if not changes:
        raise ValueError("no string mappings supplied")
    data.extend(b"\0" * (-len(data) % 4))
    struct.pack_into("<i", data, 76, len(data))
    after = inspect(data)
    if before["checksum"] != after["checksum"]:
        raise AssertionError("model checksum changed")
    # Independently prove every old byte outside the explicit int fields survived.
    restored_prefix = bytearray(data[:len(original)])
    for field in fields:
        restored_prefix[field:field + 4] = original[field:field + 4]
    if restored_prefix != original:
        raise AssertionError("unrelated MDL bytes changed")
    for change in changes:
        if after[change["table"]][change["index"]]["value"] != change["new"]:
            raise AssertionError("patched string did not round-trip")
    return bytes(data), {"before": before, "after": after, "changes": changes}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--material", action="append", default=[], metavar="OLD=NEW")
    parser.add_argument("--search-path", action="append", default=[], metavar="OLD=NEW")
    args = parser.parse_args()
    original = args.input.read_bytes()
    if args.output:
        if args.output.resolve() == args.input.resolve() or args.output.exists():
            parser.error("output must be a new, separate file")
        data, report = patch(original, mappings(args.material), mappings(args.search_path))
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(data)
    else:
        if args.material or args.search_path:
            parser.error("string mappings require --output")
        report = inspect(original)
    print(json.dumps(report, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
