"""One-time old-inventory migration to the unmodified 2023 Legacy schema.

--dry-run validates and prints a plan without writing files. --output writes a
new isolated local-save directory and migration_report.json. There is no in-place
mode. The game never reads the migration rules in this tool.
"""
from __future__ import annotations

import argparse
from collections import Counter
import copy
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import sys
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from offline_inventory_catalog import read_keyvalues
from add_offline_graffiti import parse_vdf, encode_vdf


# (canonical ID, exact internal name, canonical definition SHA256). The two
# omitted old pearlescent values, 12000/12002, equal the explicit Legacy zero.
# These are migration inputs, never runtime paint aliases.
PAINTS = {
    12000: (1073, 'gs_m4a1_vertigo', '99430442fc2f74ae9d0b0447b612e41e9f4235ce1cf5d95fffdda1a23fcc23d3'),
    12001: (1134, 'gs_mp9_starlight', '4c83b3539253f4bb54b8dc7fef8691e31e169eaa44696a18dc680675ea4cb002'),
    12002: (1090, 'cu_deagle_kitch', 'b5aac49aa053c55936cbd47a968e3cb0b77311324880bf02097ab2682da9df58'),
    12003: (10068, 'specialist_fbi', 'd81800051f432226ec1e6eb7fdcae1d2260358fd190af3e35f2bbc929a539810'),
    12004: (962, 'cu_deag_printstream', '6566ed8385c4aa665543405f445e0e1707e5b86c77e448f68d001ac4259d7ec9'),
    12005: (984, 'cu_m4a1s_printstream', 'f041cddc638573f7d98a5258accc6ac9f59a848a22cbe3b896c1716806a985a0'),
    12006: (1142, 'cu_usp_printstream', '6a4af91d0f850b5845ba132bbd6d67ae46d6f2603c7161ddf460a551c8917c33'),
    12007: (947, 'cu_mac10_nacre', '5ada5a9f94f3ef9b61103de47d4669cca2fcb7451d04f4cb5182dd77ee998604'),
    12008: (991, 'cu_usp_krokos', '0f221147ebcb8f69ff2f432bb763b93fdacac47a3eb44bfa1aafc6927390cd06'),
    12009: (1141, 'cu_ak47_nightwish', '990dad47ec23c25243fc70ef1c3d6f1d1b7cdf2f3699ab4bdf22b68f309ab374'),
    12010: (1221, 'cu_ak_head_shot_holo', 'b72171886645e7e659add29fe35d8c34e87c0dc8a342fe4bab34ad663468bdfb'),
    12011: (727, 'am_bloom_blue', 'a60bcba6ba76774b0e9ccfb9f16a66e5435f35124a00ddb1a627a909681b8e27'),
    12012: (756, 'gs_awp_gungnir', 'e2ae20aa1456e4c49ab3c92bdf6481a7c6ae7ba9725beeb729521700c6e2c103'),
    12013: (759, 'am_jorm_blue', 'a3fc0bad943bd8069db2e218ccd6b3024990fc271ed78beda2673f0e514ff012'),
    12014: (867, 'am_stained_glass', '6e65bc0a0534d6303da101d100d57924dfb6ec63d670087bbadcb457fd11d844'),
    12015: (958, 'cu_negev_ultralight', '1c8cd6e02ea113b701162add7122c10d30e3128b6cb2bd43fc949eddfa513dbe'),
    12016: (971, 'cu_m4a4_queenfairy', '08aa56f32a97a785f8a017195850e3734450a0d52a03c9e33885aaa6f301f068'),
    12017: (975, 'gs_awp_exoskeleton', 'd96abb228141e0de688facb132334cb61562d516c2a212a0046cef5db6644a27'),
    12018: (999, 'am_numbers_magenta', 'f645000820570051fc3fe0a1abfeb8ff3ef087ed76324176a9c83c444192071c'),
    12019: (1017, 'am_m4a1s_bluesmoke', '3d1ff4bbd7931c850de28bec4d7eef2c6a7967a149a809a0896145913e6affb9'),
    12020: (1039, 'gs_glock_polymer', 'fe85b8997aae010441f0015a3650dd0bc87617f437fdc6b20939d0e29aa91086'),
    12021: (1041, 'cu_m4a4_love', 'c3c93b5e366d4cc8218fe660777062b3b441a4a30564907c3c4e09807ded8571'),
    12022: (1063, 'gs_m4a4_coalition', '1a2ccb60ee08b4110062de9cbc7c16963a5d2c2ea30434433f3430288473a88f'),
    12023: (1072, 'hy_geometric_steps_pearl', 'a39b4053016a993c20e7246bdbb23df65556c81da32747e3da46feb5c4d5cac2'),
    12024: (1129, 'cu_g3sg1_glade', '8556e006017dc7e4da6209199bbe15c97417e4237ab600b786f17bfa93c7e03a'),
    12025: (1143, 'cu_ak47_cogthings', '57d8ad9ed40c316705176cdd9c7aacf27c032c2d61c1d1c58d8875acd4db5c56'),
    12026: (1145, 'gs_revolver_purple_elite', '8799e138697d8c9623b7ac1924c4ded109341393df9d0c1e8a75cdb29fa53c56'),
    12027: (1245, 'gs_mag7_goold', '0403e2d5daa2082b7e730cedd0a55a7bf0d36188f2f75a9f2d7df6b6faaa3681'),
}
MUSIC = {1: (70, 'valve_csgo_01', '88bdc837a013e61f93bb2e1872c9ba0bfc684efabebaa4f9f7f417a1b528581b')}
SAVE_NAMES = ('stub_items.txt', 'csgo2019_inventory_attributes.vdf', 'csgo2019_stattrak_counts.dat')
HEADER = struct.Struct('<IIQIIQQQIII')
COUNT_RECORD = struct.Struct('<QQIIIII')


def sha(data):
    return hashlib.sha256(data).hexdigest()


def definition_hash(value, paint=False):
    if paint:
        value = dict(value, pearlescent=value.get('pearlescent', '0.000000'))
    return sha(json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(',', ':')).encode())


def verify_rules(schema):
    for section, rules in (('paint_kits', PAINTS), ('music_definitions', MUSIC)):
        for old, (canonical, name, fingerprint) in rules.items():
            matches = [int(k) for k, v in schema[section].items() if v.get('name') == name and k.isdecimal()]
            value = schema[section].get(str(canonical))
            if matches != [canonical] or not value or definition_hash(value, section == 'paint_kits') != fingerprint:
                raise ValueError(f'Canonical {section} definition changed: {old} -> {canonical} ({name})')
    if any(str(old) in schema['paint_kits'] for old in PAINTS):
        raise ValueError('Use the original Legacy schema, without old paint aliases')


def canonical(kind, extra):
    rules = PAINTS if kind == 1 else MUSIC if kind == 2 else {}
    return rules[extra][0] if extra in rules else extra


def resolve_item(schema, definition):
    def resolve(value, active=()):
        result = {}
        for prefab in value.get('prefab', '').split():
            if prefab in active or prefab not in schema['prefabs']:
                raise ValueError('Invalid prefab inheritance: ' + prefab)
            result.update(resolve(schema['prefabs'][prefab], active + (prefab,)))
        result.update(value)
        return result
    return resolve(schema['items'][str(definition)])


def is_character(schema, definition):
    value = resolve_item(schema, definition)
    return (value.get('item_class') == 'wearable_item' and value.get('item_slot') == 'customplayer'
            and value.get('item_sub_position') == 'customplayer')


def inventory(data):
    if not data or len(data) > 8 * 1024 * 1024 or not data.endswith(b'\n') or b'\0' in data:
        raise ValueError('Inventory must be nonempty, <=8MiB, NUL-free and end with LF')
    records = {}
    lines = []
    for number, raw in enumerate(data.splitlines(keepends=True), 1):
        text = raw[3:] if number == 1 and raw.startswith(b'\xef\xbb\xbf') else raw
        if not text.strip() or text.lstrip().startswith(b'#'):
            lines.append((raw, None))
            continue
        fields = list(re.finditer(rb'\S+', raw))
        values = [m.group() for m in fields]
        if number == 1:
            values[0] = values[0].removeprefix(b'\xef\xbb\xbf')
        if len(values) < 7 or len(raw) > 255:
            raise ValueError(f'Invalid inventory row {number}')
        item, definition, kind, extra, quality, rarity = map(int, values[:6])
        wear = float(values[6])
        if (not 0 < item < 0xf000000000000000 or item in records or not 0 < definition <= 65535
                or kind not in range(5) or not 0 <= extra <= 65535 or not math.isfinite(wear) or not 0 <= wear <= 1):
            raise ValueError(f'Invalid or duplicate inventory identity on row {number}')
        bare = [i for i in range(7, len(values)) if b':' not in values[i]]
        if len(bare) % 2 or any(not values[i].isdigit() for i in bare):
            raise ValueError(f'Malformed equipped pairs on row {number}')
        equips = [(int(values[bare[i]]), int(values[bare[i + 1]]), bare[i + 1]) for i in range(0, len(bare), 2)]
        if any(not 0 <= team < 4 or not 0 <= slot < 57 for team, slot, _ in equips):
            raise ValueError(f'Invalid equipped position on row {number}')
        row = dict(id=item, definition=definition, kind=kind, extra=extra, quality=quality, rarity=rarity,
                   fields=fields, values=values, equips=equips, line=number)
        records[item] = row
        lines.append((raw, row))
    return records, lines


def replace_fields(raw, fields, updates):
    for index, value in sorted(updates.items(), reverse=True):
        field = fields[index]
        raw = raw[:field.start()] + value + raw[field.end():]
    return raw


def migrate_rows(data, schema):
    before, lines = inventory(data)
    output, changes = [], []
    for raw, row in lines:
        if row is None:
            output.append(raw)
            continue
        if str(row['definition']) not in schema['items']:
            raise ValueError(f'Missing Legacy definition {row["definition"]}')
        updates = {}
        extra = canonical(row['kind'], row['extra'])
        detail = dict(id=str(row['id']), definition=row['definition'], kind=row['kind'])
        if extra != row['extra']:
            updates[3] = str(extra).encode('ascii')
            detail.update(old_extra=row['extra'], new_extra=extra)
        changed_equips = []
        if any(team in (2, 3) and slot == 46 for team, slot, _ in row['equips']) and is_character(schema, row['definition']):
            for team, slot, token in row['equips']:
                if team in (2, 3) and slot == 46:
                    updates[token] = b'38'
                    changed_equips.append(dict(team=team, old_slot=46, new_slot=38))
        if changed_equips:
            detail['agent_equips'] = changed_equips
        new = replace_fields(raw, row['fields'], updates)
        if updates:
            new_fields = list(re.finditer(rb'\S+', new))
            reverse = {index: row['fields'][index].group() for index in updates}
            if replace_fields(new, new_fields, reverse) != raw:
                raise ValueError('A non-reference byte changed')
            changes.append(detail)
        output.append(new)
    migrated = b''.join(output)
    after, _ = inventory(migrated)
    if set(before) != set(after):
        raise ValueError('Unique item IDs changed')
    validate_rows(after, schema)
    return migrated, before, after, changes


def validate_rows(records, schema):
    occupied = {}
    icons = schema.get('alternate_icons2', {}).get('weapon_icons', {})
    for row in records.values():
        kind, extra, definition = row['kind'], row['extra'], row['definition']
        if str(definition) not in schema['items']:
            raise ValueError(f'Missing item definition: {definition}')
        section = {1: 'paint_kits', 2: 'music_definitions', 3: 'sticker_kits', 4: 'sticker_kits'}.get(kind)
        if section and str(extra) not in schema[section]:
            raise ValueError(f'Unresolved {section}/{extra} on item {row["id"]}')
        if kind == 1 and not any(str((definition << 16) + (extra << 2) + wear) in icons for wear in range(3)):
            raise ValueError(f'No canonical paint/definition icon: {definition}/{extra}')
        for token in row['values'][7:]:
            if token.startswith(b'stk:'):
                for attached in token[4:].split(b','):
                    slot, kit = attached.split(b'=', 1)
                    kit = kit.split(b'@', 1)[0]
                    if not slot.isdigit() or kit.decode('ascii') not in schema['sticker_kits']:
                        raise ValueError('Unresolved attached sticker')
        for team, slot, _ in row['equips']:
            if (team, slot) in occupied:
                raise ValueError(f'Equipped-slot collision: {team}/{slot}')
            occupied[team, slot] = row['id']


def migrate_metadata(data, before, after, schema):
    root = parse_vdf(data)
    if root.get('version') != '2' or int(root.get('count', '-1')) != len(root.get('items', {})):
        raise ValueError('Unsupported/malformed attributes sidecar')
    updated = copy.deepcopy(root)
    changes = []
    attributes = 0
    for item, value in root.get('items', {}).items():
        row = before.get(int(item))
        definition, extra = int(value['definition']), int(value['extra'])
        if not row or (definition != row['definition'] and {definition, row['definition']} != {1348, 1349}) or extra != row['extra']:
            raise ValueError('Attributes sidecar identity mismatch: ' + item)
        for index in value.get('attributes', {}):
            attributes += 1
            if index not in schema['attributes']:
                raise ValueError('Unknown metadata attribute: ' + index)
        target = after[int(item)]['extra']
        if target != extra:
            changed = updated['items'][item]
            changed['extra'] = str(target)
            # Public metadata's attr 166 is a concrete music-kit reference.
            if definition == 1314 and '166' in changed.get('attributes', {}):
                attr = changed['attributes']['166']
                if attr.get('float') != '0' or int(attr['bits'], 0) != extra:
                    raise ValueError('Invalid music reference in metadata')
                attr['bits'] = f'0x{target:016x}'
            changes.append(dict(id=item, old_extra=extra, new_extra=target))
    output = encode_vdf(updated) if changes else data
    if parse_vdf(output) != updated:
        raise ValueError('Attributes serialization changed values')
    return output, dict(records=len(root.get('items', {})), attributes=attributes,
                        changed_records=changes, bytes_unchanged=output == data), int(root['account'])


def parse_counts(data):
    if len(data) < 72 or data[:8] != b'CSSTCNT1':
        raise ValueError('Unsupported StatTrak ledger')
    expected = struct.unpack_from('<I', data, len(data) - 4)[0]
    if zlib.crc32(data[:-4]) != expected:
        raise ValueError('StatTrak ledger CRC32 mismatch')
    version, account, revision, count, sessions, tool, first, second, kind, a, b = HEADER.unpack_from(data, 8)
    if version != 1 or not account or count > 4096 or sessions > 8192 or len(data) != 72 + count * 36 + sessions * 12:
        raise ValueError('Invalid StatTrak header/length')
    records = []
    seen = set()
    for i in range(count):
        at = 8 + HEADER.size + i * COUNT_RECORD.size
        values = COUNT_RECORD.unpack_from(data, at)
        item, generation, definition, extra, score_type, base, value = values
        if (not 0 < item < 0xf000000000000000 or item in seen or not 0 < definition <= 65535
                or extra > 65535 or score_type > 1 or (score_type == 1) != (definition == 1314)
                or value < base or generation > revision):
            raise ValueError('Invalid StatTrak record')
        seen.add(item)
        records.append((at, values))
    session_ids = set()
    for i in range(sessions):
        session, sequence = struct.unpack_from('<QI', data, 68 + count * 36 + i * 12)
        if not session or not sequence or session in session_ids:
            raise ValueError('Invalid StatTrak session')
        session_ids.add(session)
    if tool or first or second or kind or a or b:
        raise ValueError('Finish pending StatTrak swap recovery before migration')
    return account, records, expected


def migrate_counts(data, before, after, account):
    ledger_account, records, old_crc = parse_counts(data)
    if account and account != ledger_account:
        raise ValueError('Ledger/attributes account mismatch')
    output = bytearray(data)
    changes = []
    for at, values in records:
        item, generation, definition, extra, score_type, base, value = values
        row = before.get(item)
        if not row or row['definition'] != definition or row['extra'] != extra or row['quality'] != 9 or row['kind'] != (2 if score_type else 1):
            raise ValueError('StatTrak inventory identity mismatch: ' + str(item))
        target = after[item]['extra']
        if target != extra:
            struct.pack_into('<I', output, at + 20, target)
            changes.append(dict(id=str(item), old_extra=extra, new_extra=target, count=value, base=base))
    struct.pack_into('<I', output, len(output) - 4, zlib.crc32(output[:-4]))
    _, verified, new_crc = parse_counts(output)
    for (_, old), (_, new) in zip(records, verified):
        if old[:3] != new[:3] or old[4:] != new[4:]:
            raise ValueError('Non-reference StatTrak state changed')
    return bytes(output), dict(records=len(records), changed_records=changes,
                               old_crc32=f'{old_crc:08x}', new_crc32=f'{new_crc:08x}',
                               counters_sessions_generation_revision_preserved=True)


def plan(source, schema_path):
    schema = read_keyvalues(schema_path)
    verify_rules(schema)
    blobs = {name: (source / name).read_bytes() for name in SAVE_NAMES if (source / name).is_file()}
    if 'stub_items.txt' not in blobs:
        raise ValueError('Missing source stub_items.txt')
    output = {}
    output['stub_items.txt'], before, after, changes = migrate_rows(blobs['stub_items.txt'], schema)
    account = None
    metadata = None
    if 'csgo2019_inventory_attributes.vdf' in blobs:
        name = 'csgo2019_inventory_attributes.vdf'
        output[name], metadata, account = migrate_metadata(blobs[name], before, after, schema)
    ledger = None
    if 'csgo2019_stattrak_counts.dat' in blobs:
        name = 'csgo2019_stattrak_counts.dat'
        output[name], ledger = migrate_counts(blobs[name], before, after, account)
    report = dict(format=1, source=str(source), canonical_schema=str(schema_path.resolve()),
                  canonical_schema_sha256=sha(schema_path.read_bytes()), items=len(before),
                  inventory_changes=changes, paint_rows_changed=sum('old_extra' in x and x['kind'] == 1 for x in changes),
                  music_rows_changed=sum('old_extra' in x and x['kind'] == 2 for x in changes),
                  agent_equips_changed=sum(len(x.get('agent_equips', [])) for x in changes),
                  equip_count=sum(len(x['equips']) for x in before.values()),
                  metadata=metadata, stattrak=ledger,
                  input_sha256={name: sha(data) for name, data in blobs.items()},
                  output_sha256={name: sha(data) for name, data in output.items()},
                  invariants=['unique item IDs, definitions, quality/rarity, wear, seed, stickers, spray uses and names preserved',
                              'only known character definitions move old agent equipped slot 46 to canonical 38',
                              'no schema overlays, runtime aliases or item grants'], unresolved_references=0)
    for name, data in blobs.items():
        if (source / name).read_bytes() != data:
            raise ValueError('Source save changed during validation: ' + name)
    return blobs, output, report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True, help='Read-only old account local-save directory')
    parser.add_argument('--schema', type=Path, required=True, help='Official unmodified Legacy items_game.txt or VPK')
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--dry-run', action='store_true')
    mode.add_argument('--output', type=Path, help='New empty isolated output directory; never an input directory')
    args = parser.parse_args()
    source = args.source.resolve()
    blobs, output, report = plan(source, args.schema)
    if args.output:
        destination = args.output.resolve()
        canonical = args.schema.resolve()
        official_root = canonical.parent.parent if canonical.suffix.lower() == '.vpk' else canonical.parents[3]
        if destination == official_root or destination.is_relative_to(official_root):
            raise ValueError('Output must not be inside the official Legacy installation')
        if destination == source or destination.is_relative_to(source) or source.is_relative_to(destination):
            raise ValueError('Output must be isolated from the source account directory')
        if destination.exists() and any(destination.iterdir()):
            raise ValueError('Output directory must be empty')
        destination.mkdir(parents=True, exist_ok=True)
        for name, data in output.items():
            target = (destination / name).resolve()
            if not target.is_relative_to(destination):
                raise ValueError('Output path escapes isolated directory')
            with target.open('xb') as stream:
                stream.write(data)
            if sha(target.read_bytes()) != report['output_sha256'][name]:
                raise ValueError('Output verification failed: ' + name)
        _, _, check = plan(destination, args.schema)
        if check['inventory_changes'] or check['stattrak'] and check['stattrak']['changed_records']:
            raise ValueError('Migrated copy is not idempotent')
        (destination / 'migration_report.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
        for name, data in blobs.items():
            if (source / name).read_bytes() != data:
                raise ValueError('Read-only source changed: ' + name)
    print(json.dumps({key: report[key] for key in ('items', 'paint_rows_changed', 'music_rows_changed',
                                                  'agent_equips_changed', 'equip_count', 'unresolved_references',
                                                  'metadata', 'stattrak')}, ensure_ascii=False))


if __name__ == '__main__':
    main()
