"""Generate an editable catalog from local items_game.txt or VPK; merge into Goldy's save.

Generate: python tools/offline_inventory_catalog.py --schema <items_game.txt|*_dir.vpk> --catalog <json>
Add a few case-eligible StatTrak variants: --stattrak-per-definition 1
Preview:  python tools/offline_inventory_catalog.py --catalog <json> --inventory <stub_items.txt>
Apply with the game closed: add --apply. Existing rows and equipped state are preserved.
"""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re


def merge_values(destination, source):
    for key, value in source.items():
        if isinstance(value, dict) and isinstance(destination.get(key), dict):
            merge_values(destination[key], value)
        else:
            destination[key] = value


def read_keyvalues(path):
    # Preserve Windows paths and UTF-8 text; no eval or external parser dependency.
    if path.suffix.lower() == '.vpk':
        from vpk_extract import extract, read_tree
        entries, _ = read_tree(path)
        schema_name = 'scripts/items/items_game.txt'
        if schema_name not in entries:
            raise ValueError(f'{path}: missing {schema_name}')
        text = extract(path, entries[schema_name]).decode('utf-8-sig')
    else:
        text = path.read_text(encoding="utf-8-sig")
    tokens = re.finditer(r'(?P<comment>//[^\n]*)|"(?P<quoted>(?:\\.|[^"\\])*)"|(?P<brace>[{}])|(?P<bare>[^\s{}"]+)', text)
    values = []
    for token in tokens:
        if token.group('comment') is not None:
            continue
        quoted = token.group('quoted')
        values.append(quoted.replace('\\"', '"').replace('\\\\', '\\') if quoted is not None
                      else token.group('brace') or token.group('bare'))
    position = 0

    def block(nested=False):
        nonlocal position
        result = {}
        while position < len(values):
            key = values[position]
            position += 1
            if key == '}':
                if not nested:
                    raise ValueError('Unexpected closing brace')
                return result
            if position >= len(values):
                raise ValueError('Missing value: ' + key)
            value = values[position]
            position += 1
            # items_game contains repeated sections for successive content updates.
            merge_values(result, {key: block(True) if value == '{' else value})
        if nested:
            raise ValueError('Unclosed block')
        return result

    return block()['items_game']


def make_catalog(schema_path, stattrak_per_definition=0):
    schema = read_keyvalues(schema_path)
    prefabs = schema.get('prefabs', {})

    def resolve(item, active=()):
        result = {}
        for name in item.get('prefab', '').split():
            if name in active:
                raise ValueError('Prefab cycle: ' + name)
            result.update(resolve(prefabs.get(name, {}), active + (name,)))
        result.update(item)
        return result

    definitions = {int(key): resolve(value) for key, value in schema['items'].items() if key.isdigit()}
    paintkits = schema['paint_kits']
    default_paint = paintkits.get('0', {})
    catalog = {}

    def add(definition, extra, kind, category, label, wear=0.01, stattrak=False):
        key = (definition, extra, kind, stattrak)
        catalog[key] = dict(definition=definition, extra=extra, kind=kind,
                            category=category, label=label, wear=wear, stattrak=stattrak)

    # Official schema key: (definition << 16) + (paint << 2) + wear bucket.
    # Icon entries supply valid combinations rather than a weapon x paint cross product.
    for key in schema.get('alternate_icons2', {}).get('weapon_icons', {}):
        if not key.isdigit():
            continue
        encoded = int(key)
        if encoded >> 32:
            continue
        definition, paint = encoded >> 16, (encoded & 0xffff) >> 2
        item, kit = definitions.get(definition), paintkits.get(str(paint))
        if not item or not kit or not paint:
            continue
        if item.get('item_class') == 'wearable_item':
            category = 'glove'
        elif item.get('item_class', '').startswith('weapon_'):
            category = 'knife' if item['item_class'] == 'weapon_knife' else 'weapon'
        else:
            continue
        wear = max(float(kit.get('wear_remap_min', default_paint.get('wear_remap_min', 0))),
                   min(0.01, float(kit.get('wear_remap_max', default_paint.get('wear_remap_max', 1)))))
        add(definition, paint, 1, category, item.get('name', '') + ' / ' + kit.get('name', ''), wear)

    for definition, item in definitions.items():
        if item.get('item_class') == 'weapon_knife':
            add(definition, 0, 0, 'knife', item.get('name', ''))

    music_items = [definition for definition, item in definitions.items()
                   if item.get('item_slot') == 'musickit' and item.get('name') == 'musickit']
    if len(music_items) != 1:
        raise ValueError('Music kit definition is not unique in schema')
    for key, music in schema.get('music_definitions', {}).items():
        if key.isdigit() and int(key) > 0:
            add(music_items[0], int(key), 2, 'music', music.get('name', ''))

    for key, sticker in schema.get('sticker_kits', {}).items():
        if not key.isdecimal() or not 0 < int(key) <= 65535:
            continue
        name = sticker.get('name', '')
        material = sticker.get('sticker_material', '')
        graffiti = name.lower().startswith('spray_') or (
            int(sticker.get('tournament_event_id', 0)) > 0
            and not int(sticker.get('tournament_player_id', 0))
            and name.lower().endswith('_graffiti') and material.lower().endswith('_graffiti'))
        if material and not graffiti:
            add(1209, int(key), 3, 'sticker', 'sticker / ' + name, wear=0.0)

    if stattrak_per_definition:
        # Use ordinary weapon-case contents. Collection/souvenir skins and
        # gloves do not become StatTrak merely because an icon exists.
        def inherits(prefab_names, target, active=()):
            for name in prefab_names.split():
                if name == target:
                    return True
                if name not in active and inherits(prefabs.get(name, {}).get('prefab', ''), target, active + (name,)):
                    return True
            return False

        loot_lists = schema.get('client_loot_lists', {})
        eligible, visited = set(), set()

        def visit(name):
            if name in visited:
                return
            visited.add(name)
            for entry in loot_lists.get(name, {}):
                if entry in loot_lists:
                    visit(entry)
                elif match := re.fullmatch(r'\[([^]]+)\](.+)', entry):
                    eligible.add((match[2], match[1]))

        for item in definitions.values():
            if not inherits(item.get('prefab', ''), 'weapon_case'):
                continue
            series = item.get('attributes', {}).get('set supply crate series', {})
            if isinstance(series, dict):
                series = series.get('value', '')
            root = schema.get('revolving_loot_lists', {}).get(str(series), item.get('loot_list_name', ''))
            visit(root)

        rarities = {name: int(value.get('value', 0)) for name, value in schema.get('rarities', {}).items()}
        paint_rarities = schema.get('paint_kits_rarity', {})

        def rank(item):
            kit_name = paintkits[str(item['extra'])]['name']
            return (-rarities.get(paint_rarities.get(kit_name, ''), 0), item['extra'])

        # This backend normalizes rare knives to quality 3 and removes their
        # kill-eater attribute on load. Offer only supported gun variants.
        candidates = [item for item in catalog.values()
                      if item['category'] == 'weapon' and item['kind'] == 1
                      and (definitions[item['definition']]['name'], paintkits[str(item['extra'])]['name']) in eligible]
        selected = Counter()
        for item in sorted(candidates, key=rank):
            definition = item['definition']
            if selected[definition] >= stattrak_per_definition:
                continue
            add(definition, item['extra'], item['kind'], item['category'],
                item['label'] + ' / StatTrak', item['wear'], stattrak=True)
            selected[definition] += 1

    return dict(format=1, source=str(schema_path.resolve()), stattrak_per_definition=stattrak_per_definition,
                items=[catalog[key] for key in sorted(catalog)])


def merge_inventory(catalog, path, apply):
    # Backend reads at startup, then owns the in-memory save. Never edit a live save.
    previous = path.read_bytes() if path.exists() else b''
    text = previous.decode('utf-8-sig')
    owned, ids = set(), set()
    for line in text.splitlines():
        fields = line.split()
        if not fields or line.lstrip().startswith('#'):
            continue
        if len(fields) < 7:
            raise ValueError('Malformed existing inventory row; refusing to rewrite')
        item_id, definition, kind, extra, quality = map(int, fields[:5])
        if item_id in ids:
            raise ValueError('Duplicate existing item ID')
        ids.add(item_id)
        owned.add((definition, extra, kind, quality == 9))
    next_id = max(ids, default=100000) + 1
    additions = []
    for item in catalog['items']:
        definition, extra, kind = (int(item[name]) for name in ('definition', 'extra', 'kind'))
        wear, stattrak = float(item['wear']), bool(item['stattrak'])
        if not (0 < definition <= 65535 and 0 <= extra <= 65535 and kind in (0, 1, 2, 3)
                and math.isfinite(wear) and 0 <= wear <= 1):
            raise ValueError('Invalid catalog item: ' + str(item))
        if kind == 3 and (definition != 1209 or not extra or stattrak):
            raise ValueError('Invalid sticker catalog item: ' + str(item))
        key = (definition, extra, kind, stattrak)
        if key in owned:
            continue
        # Quality/rarity are normalized by the backend's metadata tables on load.
        # Plain acknowledged backpack positions avoid thousands of new-item popups.
        row = f'{next_id} {definition} {kind} {extra} {9 if stattrak else 4} 1 {wear:.6f} pos:{next_id}'
        if stattrak:
            row += ' ke:0'
        additions.append(row)
        owned.add(key)
        next_id += 1
    print(f'Existing: {len(ids)}; add: {len(additions)}; total: {len(ids) + len(additions)}')
    if apply and additions:
        import os
        if os.name == 'nt':
            import subprocess
            # A terminated process object can remain in tasklist with zero threads
            # while a debugger holds its handle. It cannot write the save anymore.
            query = ("Get-CimInstance Win32_Process | Where-Object { $_.Name -in "
                     "@('csgo.exe','csgo_win64.exe','srcds.exe','srcds_win64.exe','srcds_x64.exe') "
                     "-and $_.ThreadCount -gt 0 } | Select-Object ProcessId | ConvertTo-Json -Compress")
            output = subprocess.check_output(['powershell.exe', '-NoProfile', '-Command', query],
                                             text=True, creationflags=subprocess.CREATE_NO_WINDOW)
            if output.strip():
                raise RuntimeError('Close all game/server processes before applying the inventory')
        path.parent.mkdir(parents=True, exist_ok=True)
        prefix = previous + (b'\n' if previous and not previous.endswith(b'\n') else b'')
        merged = prefix + ('\n'.join(additions) + '\n').encode('utf-8')
        if (path.read_bytes() if path.exists() else b'') != previous:
            raise RuntimeError('Inventory changed during generation')
        temporary = path.with_name(path.name + '.importing')
        try:
            temporary.write_bytes(merged)
            temporary.replace(path)
        finally:
            if temporary.exists():
                temporary.unlink()
        print('Applied:', path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--schema', type=Path)
    parser.add_argument('--catalog', type=Path, required=True)
    parser.add_argument('--inventory', type=Path)
    parser.add_argument('--apply', action='store_true')
    parser.add_argument('--stattrak-per-definition', type=int, default=0,
                        help='Generate this many case-eligible StatTrak gun skins per weapon (default: 0)')
    args = parser.parse_args()
    if args.apply and not args.inventory:
        parser.error('--apply requires --inventory')
    if not 0 <= args.stattrak_per_definition <= 10:
        parser.error('--stattrak-per-definition must be between 0 and 10')
    if args.stattrak_per_definition and not args.schema:
        parser.error('--stattrak-per-definition requires --schema')
    if args.schema:
        catalog = make_catalog(args.schema, args.stattrak_per_definition)
        args.catalog.parent.mkdir(parents=True, exist_ok=True)
        args.catalog.write_text(json.dumps(catalog, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    else:
        catalog = json.loads(args.catalog.read_text(encoding='utf-8-sig'))
    print('Catalog:', dict(Counter(item['category'] for item in catalog['items'])))
    print('StatTrak:', sum(bool(item['stattrak']) for item in catalog['items']))
    if args.inventory:
        merge_inventory(catalog, args.inventory, args.apply)


if __name__ == '__main__':
    main()
