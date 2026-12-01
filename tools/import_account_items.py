#!/usr/bin/env python3
"""Settlement (account) items and their value, for point-delivery quests ("…pts入手").

Which items are settlement items comes from the MHGU database's `account` flag (item ids are the game's); each
one's sell price is read from the game's own table\\itemData (resident.arc): 44-byte records after an 8-byte
header, the sell price a u32 at +19 (Powderstone 3000, Dragon Healing Crystal 5000, Herbivore Egg 1000).
The quests' points are taken to be the sell price (a 1000pts goal = one Herbivore Egg); the companion says so.

Adds  "accountItems": {"<item id>": sell price}  to dex_field.json.

    tools/import_account_items.py --romfs game/romfs --db mhgu.db --input dex_field.json --output dex_field.json
"""
import argparse
import json
import os
import sqlite3
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_dex_equipment import archive  # noqa: E402  (the repo's arc reader)
from pathlib import Path  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--romfs', required=True)
    ap.add_argument('--db', required=True)
    ap.add_argument('--input', required=True)
    ap.add_argument('--output', required=True)
    a = ap.parse_args()
    data = archive(Path(a.romfs) / 'nativeNX' / 'arc' / 'resident.arc')['table\\itemData']
    count = struct.unpack_from('<I', data, 4)[0]
    if len(data) != 8 + 44 * count:
        raise SystemExit(f'itemData: {len(data)} bytes is not 8 + 44 x {count}')
    ids = [r[0] for r in sqlite3.connect(a.db).execute('select _id from items where account != 0')]
    out = {}
    for i in ids:
        if i >= count or struct.unpack_from('<I', data, 8 + 44 * i)[0] != i:
            raise SystemExit(f'item {i}: not where itemData should have it')
        out[str(i)] = struct.unpack_from('<I', data, 8 + 44 * i + 19)[0]
    if out.get('2110') != 3000:
        raise SystemExit('Powderstone is not 3000: the record layout differs')
    field = json.load(open(a.input, encoding='utf-8'))
    field['accountItems'] = out
    json.dump(field, open(a.output, 'w', encoding='utf-8'), ensure_ascii=False, separators=(',', ':'))
    print('settlement items', len(out), 'top', sorted(out.items(), key=lambda t: -t[1])[:3])


if __name__ == '__main__':
    main()
