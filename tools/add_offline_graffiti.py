"""Append local graffiti presets; dry-run unless --apply is given.

python tools/add_offline_graffiti.py --schema <items_game.txt> --inventory <stub_items.txt> --exclude-kit 2420 --exclude-kit 2435 --refill-existing

Existing item identities, colors and equipment are retained. Monochrome presets
rotate through the schema palette; full-color/event presets use tint 0. This is
a local preset policy, not a claim about the official GC's random distribution.
"""
import argparse
from collections import Counter
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from offline_inventory_catalog import read_keyvalues

MAX_ID = 0xEFFFFFFFFFFFFFFF
MAX_SIZE = 8 * 1024 * 1024
UINT32 = 0xFFFFFFFF


def number(value, maximum=UINT32):
    if not re.fullmatch(r"[0-9]+", str(value)):
        raise ValueError("Expected an unsigned decimal: " + str(value))
    value = int(value)
    if value > maximum:
        raise ValueError("Integer out of range")
    return value


def parse_vdf(data):
    text = data.decode("utf-8-sig")
    tokens = []
    pattern = re.compile(r'\s+|//[^\n]*|"((?:\\.|[^"\\])*)"|([{}])|([^\s{}"]+)')
    at = 0
    for match in pattern.finditer(text):
        if match.start() != at:
            raise ValueError("Malformed metadata")
        at = match.end()
        if match[1] is not None:
            tokens.append(match[1].replace('\\"', '"').replace('\\\\', '\\'))
        elif match[2]:
            tokens.append(match[2])
        elif match[3]:
            if match[3].startswith(("#", "[")):
                raise ValueError("Metadata directives/conditions are unsupported")
            tokens.append(match[3])
    if at != len(text):
        raise ValueError("Malformed metadata tail")
    index = 0

    def block(nested=False):
        nonlocal index
        result, seen = {}, set()
        while index < len(tokens):
            key = tokens[index]
            index += 1
            if key == "}":
                if not nested:
                    raise ValueError("Unexpected metadata closing brace")
                return result
            if key == "{" or key.casefold() in seen or index >= len(tokens):
                raise ValueError("Duplicate/malformed metadata key: " + key)
            seen.add(key.casefold())
            value = tokens[index]
            index += 1
            if value == "}":
                raise ValueError("Missing metadata value")
            result[key] = block(True) if value == "{" else value
        if nested:
            raise ValueError("Unclosed metadata block")
        return result

    result = block()
    if set(result) != {"offline_inventory_attributes"}:
        raise ValueError("Unexpected metadata root")
    return result["offline_inventory_attributes"]


def encode_vdf(root):
    def emit(values, depth):
        lines = []
        for key, value in values.items():
            prefix = "    " * depth
            if isinstance(value, dict):
                lines += [prefix + json.dumps(key), prefix + "{", *emit(value, depth + 1), prefix + "}"]
            else:
                lines.append(prefix + json.dumps(key) + " " + json.dumps(str(value)))
        return lines
    return ("\n".join(emit({"offline_inventory_attributes": root}, 0)) + "\n").encode("utf-8")


def catalog(schema):
    palette = sorted(number(entry["id"], 255) for entry in schema["graffiti_tints"].values())
    if not palette or not all(palette) or len(palette) != len(set(palette)):
        raise ValueError("Invalid schema graffiti palette")
    attribute = schema["attributes"].get("233", {})
    if attribute.get("name") != "spray tint id" or attribute.get("stored_as_integer") != "1":
        raise ValueError("Schema attribute 233 must be integer spray tint id")
    rarities = {key: number(value["value"], 255) for key, value in schema["rarities"].items()}
    result = {}
    for key, value in schema["sticker_kits"].items():
        if not key.isdecimal() or not 0 < int(key) <= 65535:
            continue
        name, material = value.get("name", ""), value.get("sticker_material", "")
        event = int(value.get("tournament_event_id", 0))
        player = int(value.get("tournament_player_id", 0))
        graffiti = material and (name.lower().startswith("spray_") or (
            event > 0 and not player and len(name) > 9 and len(material) > 9
            and name.lower().endswith("_graffiti") and material.lower().endswith("_graffiti")))
        if graffiti:
            rarity = rarities[value.get("item_rarity", "common")]
            if not 1 <= rarity <= 7:
                raise ValueError("Invalid graffiti rarity")
            mono = name.lower().startswith("spray_std_") and material.lower().startswith("default/")
            result[int(key)] = dict(name=name, rarity=rarity, monochrome=mono)
    return result, palette


def plan(args):
    inventory = args.inventory.read_bytes()
    if len(inventory) > MAX_SIZE or inventory and not inventory.endswith(b"\n"):
        raise ValueError("Inventory must be <=8MiB and end with LF")
    rows, used_ids, used_positions, raw_positions, owned = [], set(), set(), set(), set()
    for raw in inventory.splitlines(keepends=True):
        if not raw.strip():
            rows.append([raw, None])
            continue
        if len(raw) > 255 or not raw.endswith(b"\n"):
            raise ValueError("Inventory rows must end with LF and fit 255 bytes")
        fields = raw.decode("utf-8").split()
        if len(fields) < 7:
            raise ValueError("Malformed inventory row")
        item, definition, kind, extra, quality, rarity = [number(value, MAX_ID if i == 0 else UINT32)
            for i, value in enumerate(fields[:6])]
        wear = float(fields[6])
        if not item or item in used_ids or not 0 < definition <= 65535 or kind > 4 or extra > 65535 or not math.isfinite(wear) or not 0 <= wear <= 1:
            raise ValueError("Invalid/duplicate inventory row")
        used_ids.add(item)
        position = [token[4:] for token in fields[7:] if token.startswith("pos:")]
        if len(position) > 1:
            raise ValueError("Duplicate position token")
        if position:
            pos = number(position[0])
            effective = pos & 0xFFFF
            if effective and effective in used_positions:
                raise ValueError("Duplicate effective backpack position")
            if effective:
                used_positions.add(effective)
            raw_positions.add(pos)
        is_graffiti = definition in (1348, 1349)
        if is_graffiti and (kind != 4 or not extra):
            raise ValueError("Existing graffiti must use kind 4 and a concrete kit")
        if is_graffiti:
            owned.add(extra)
        rows.append([raw, dict(id=item, definition=definition, kit=extra, graffiti=is_graffiti)])

    metadata_path = args.metadata or args.inventory.with_name("csgo2019_inventory_attributes.vdf")
    before_metadata = metadata_path.read_bytes() if metadata_path.exists() else None
    if before_metadata is not None and len(before_metadata) > MAX_SIZE:
        raise ValueError("Metadata exceeds 8MiB")
    metadata = parse_vdf(before_metadata) if before_metadata is not None else None
    account = args.account or (number(metadata["account"]) if metadata else None)
    if account is None and args.inventory.parent.name == "local" and args.inventory.parents[1].name == "730":
        account = number(args.inventory.parents[2].name)
    if not account:
        raise ValueError("Pass --account when account cannot be read from metadata/path")
    if metadata is None:
        metadata = {"version": "2", "account": str(account), "count": "0", "items": {}}
    if metadata.get("version") != "2" or number(metadata["account"]) != account:
        raise ValueError("Only matching-account v2 metadata is supported")
    if "delete_item" in metadata or "delete_definition" in metadata:
        raise ValueError("Pending deletion metadata must be resolved before importing")
    records = metadata.setdefault("items", {})
    if not isinstance(records, dict) or number(metadata["count"], 4096) != len(records):
        raise ValueError("Metadata count does not match its records")
    inventory_by_id = {row[1]["id"]: row[1] for row in rows if row[1]}
    for key, record in records.items():
        item = number(key, MAX_ID)
        current = inventory_by_id.get(item)
        definition, extra = number(record["definition"], 65535), number(record["extra"], 65535)
        if not current or not (definition == current["definition"] or {definition, current["definition"]} <= {1348, 1349}) or extra != current["kit"] or record.get("initialized") != "1":
            raise ValueError("Metadata item is missing, mismatched or unfinished: " + key)
        used_ids.add(item)
        for value in record.get("inputs", {}).values():
            used_ids.add(int(value, 16) if value.lower().startswith("0x") else number(value, MAX_ID))
        for sticker in record.get("stickers", {}).values():
            value = sticker["tool"]
            used_ids.add(int(value, 16) if value.lower().startswith("0x") else number(value, MAX_ID))

    kits, palette = catalog(read_keyvalues(args.schema))
    selected = set(args.kit or kits) - set(args.exclude_kit)
    if not selected <= kits.keys():
        raise ValueError("Selected kit is not a legal schema graffiti kit")
    if args.monochrome_tint != "rotate" and number(args.monochrome_tint, 255) not in palette:
        raise ValueError("Monochrome tint is not in the schema palette")
    refills = []
    for row in rows:
        raw, info = row
        if not args.refill_existing or not info or info["definition"] != 1349 or info["kit"] not in selected:
            continue
        matches = list(re.finditer(rb"(?<!\S)sprays:([0-9]+)(?!\S)", raw))
        if len(matches) != 1:
            raise ValueError("Refill requires one existing sprays token")
        previous = number(matches[0][1].decode())
        if previous < args.charges:
            match = matches[0]
            row[0] = raw[:match.start(1)] + str(args.charges).encode() + raw[match.end(1):]
            refills.append(dict(id=info["id"], kit=info["kit"], before=previous, after=args.charges))
    next_id = max(used_ids, default=100000) + 1
    next_position = max((p for p in raw_positions if not p & 0xC0000000), default=0) + 1
    additions, mono_index, metadata_additions = [], 0, 0
    for kit in sorted(selected):
        entry = kits[kit]
        tint = 0
        if entry["monochrome"]:
            tint = palette[mono_index % len(palette)] if args.monochrome_tint == "rotate" else int(args.monochrome_tint)
            mono_index += 1
        if kit in owned:
            continue
        while not next_position & 0xFFFF or next_position & 0xFFFF in used_positions:
            next_position += 1
            if len(used_positions) >= 65535 or next_position > 0x3FFFFFFF:
                raise ValueError("No acknowledged backpack position remains")
        if next_id > MAX_ID:
            raise ValueError("Inventory ID space exhausted")
        pos = next_position
        used_positions.add(pos & 0xFFFF)
        row = f"{next_id} 1349 4 {kit} 4 {entry['rarity']} 0.010000 pos:{pos} sprays:{args.charges}\n"
        additions.append(dict(id=next_id, kit=kit, tint=tint, position=pos, name=entry["name"], row=row))
        if tint:
            records[str(next_id)] = {"definition": "1349", "extra": str(kit), "quality": "4", "initialized": "1",
                "attributes": {"233": {"bits": f"0x{tint:016X}", "float": "0"}}}
            metadata_additions += 1
        next_id += 1
        next_position += 1
    if len(records) > 4096:
        raise ValueError("Metadata record limit exceeded")
    metadata["count"] = str(len(records))
    after_inventory = b"".join(row[0] for row in rows) + "".join(item["row"] for item in additions).encode()
    after_metadata = encode_vdf(metadata) if metadata_additions else before_metadata
    if len(after_inventory) > MAX_SIZE or after_metadata is not None and len(after_metadata) > MAX_SIZE:
        raise ValueError("Generated save exceeds 8MiB")
    summary = dict(available_kits=len(kits), selected_kits=len(selected), existing_items=len(inventory_by_id),
        existing_selected_kits=len(selected & owned), added=len(additions), refilled=len(refills),
        final_items=len(inventory_by_id) + len(additions), metadata_added=metadata_additions,
        final_metadata_records=len(records), refills=refills,
        new_tints=dict(Counter(item["tint"] for item in additions)), additions=additions)
    return summary, [(args.inventory, inventory, after_inventory), (metadata_path, before_metadata, after_metadata)]


def apply(changes):
    if os.name == "nt":
        query = "Get-CimInstance Win32_Process | Where-Object { $_.Name -in @('csgo.exe','csgo_win64.exe','srcds.exe','srcds_win64.exe','srcds_x64.exe') -and $_.ThreadCount -gt 0 } | Select-Object ProcessId | ConvertTo-Json -Compress"
        if subprocess.check_output(["powershell.exe", "-NoProfile", "-Command", query], text=True, creationflags=subprocess.CREATE_NO_WINDOW).strip():
            raise RuntimeError("Close all game/server processes before --apply")
    changed = [(path, before, after) for path, before, after in changes if before != after]
    prepared, completed = [], []
    try:
        for path, before, after in changed:
            if (path.read_bytes() if path.exists() else None) != before:
                raise RuntimeError("Save changed while preparing: " + str(path))
            path.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.NamedTemporaryFile(prefix=path.name + ".", suffix=".new", dir=path.parent, delete=False) as file:
                file.write(after)
                file.flush()
                os.fsync(file.fileno())
                prepared.append((path, before, Path(file.name)))
        for path, before, temporary in reversed(prepared):
            if (path.read_bytes() if path.exists() else None) != before:
                raise RuntimeError("Save changed before replacement: " + str(path))
            temporary.replace(path)
            completed.append((path, before))
    except Exception:
        for path, before in reversed(completed):
            if before is None:
                path.unlink()
            else:
                path.write_bytes(before)
        raise
    finally:
        for _, _, temporary in prepared:
            if temporary.exists():
                temporary.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--schema", required=True, type=Path)
    parser.add_argument("--inventory", required=True, type=Path)
    parser.add_argument("--metadata", type=Path)
    parser.add_argument("--account", type=lambda value: number(value))
    parser.add_argument("--kit", action="append", type=lambda value: number(value, 65535))
    parser.add_argument("--exclude-kit", action="append", default=[], type=lambda value: number(value, 65535))
    parser.add_argument("--charges", type=lambda value: number(value), default=50)
    parser.add_argument("--monochrome-tint", default="rotate", help="rotate (default), or one schema palette ID")
    parser.add_argument("--refill-existing", action="store_true", help="Raise existing opened selected sprays to --charges; preserve all other tokens")
    parser.add_argument("--apply", action="store_true")
    parser.add_argument("--json", action="store_true", help="Print complete plan as JSON")
    args = parser.parse_args()
    if not args.charges:
        parser.error("--charges must be nonzero")
    try:
        summary, changes = plan(args)
        if args.json:
            print(json.dumps(summary, indent=2, ensure_ascii=False))
        else:
            print(json.dumps({key: value for key, value in summary.items() if key != "additions"}, ensure_ascii=False))
        if args.apply:
            apply(changes)
            print("Applied:", ", ".join(str(path) for path, before, after in changes if before != after))
        else:
            print("Dry-run: no files written.")
    except (ValueError, OSError, KeyError, TypeError) as error:
        parser.exit(1, str(error) + "\n")


if __name__ == "__main__":
    main()
