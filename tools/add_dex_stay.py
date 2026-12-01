#!/usr/bin/env python3
"""Adds how long each large monster stays in an area to dex_field.json, from the game's own files.

Each monster's archive arc/enemy/emNNN_VV.arc holds enemy\\map_info\\emNNN_VV (2420 bytes): from 0x70, one 86-byte
record per hunting ground (location id 1-27 in order), starting with areas 1-12 as three u16 each: seconds in the
area normal / angry / fatigued (0,0,0 = not in that area). The dex's monster id names the file: emNNN with
NNN = id & 0xff, variant VV = id >> 8 (e.g. 1031 = em007_04). Checked against Kiranico's published stay tables:
all 81 monsters with data matched on every area listed.

Adds  "stay": {"<area>": [normal, angry, fatigued]}  to each habitat and a "staySource" entry, and makes the game's
areas the habitat's roaming areas ("move"): the game file is the authority where the MHGU database or a guide differs
(they disagreed on a few grounds). Grounds the game gives a monster but the database lists none for get a habitat
with roaming areas only (start and rest unknown there).

    tools/add_dex_stay.py --romfs game/romfs --input dex_field.json --output dex_field.json
"""
import argparse
import json
import os
import struct
import zlib

FIRST, RECORD, AREAS, SIZE = 0x70, 86, 12, 2420


def member(path, key):
    b = open(path, 'rb').read()
    for i in range(struct.unpack_from('<H', b, 6)[0]):
        o = 12 + 80 * i
        name = b[o:o + 64].split(b'\0')[0].decode('latin1')
        _, comp, size, off = struct.unpack_from('<IIII', b, o + 64)
        if key in name:
            raw = b[off:off + comp]
            return raw if comp == size & 0x1FFFFFFF else zlib.decompress(raw)
    return None


def stays(data, location):
    base = FIRST + RECORD * (location - 1)
    out = {}
    for a in range(AREAS):
        v = list(struct.unpack_from('<3H', data, base + 6 * a))
        if any(v):
            out[str(a + 1)] = v
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--romfs', required=True)
    ap.add_argument('--input', required=True)
    ap.add_argument('--output', required=True)
    a = ap.parse_args()
    field = json.load(open(a.input, encoding='utf-8'))
    habitats = missing = changed = added = 0
    for m in field['monsters']:
        if m.get('small') or not m.get('habitats'):
            continue
        name = f'em{m["id"] & 0xff:03d}_{m["id"] >> 8:02d}'
        path = os.path.join(a.romfs, 'nativeNX', 'arc', 'enemy', name + '.arc')
        data = member(path, '\\map_info\\') if os.path.exists(path) else None
        if not data or len(data) != SIZE:
            missing += 1
            continue
        seen = set()
        for h in m['habitats']:
            loc = h['location'] - 100 if 101 <= h['location'] <= 104 else h['location']
            if 1 <= loc <= 27:
                seen.add(loc)
                st = stays(data, loc)
                if st:
                    if set(map(str, (h.get('move') or []) + (h.get('start') or []) + (h.get('rest') or []))) != set(st):
                        changed += 1
                    h['stay'] = st
                    h['move'] = sorted(map(int, st))
                    h['moveSource'] = 'game'
                    habitats += 1
        for loc in range(1, 28):
            st = stays(data, loc) if loc not in seen else None
            if st:
                m['habitats'].append(dict(location=loc, start=[], move=sorted(map(int, st)), rest=[], stay=st,
                                          moveSource='game'))
                added += 1
    field['staySource'] = {'name': '게임 파일 map_info', 'game': 'MHXX'}
    json.dump(field, open(a.output, 'w', encoding='utf-8'), ensure_ascii=False, separators=(',', ':'))
    print('habitats with stay times', habitats, 'roaming lists corrected', changed, 'grounds added', added,
          'monsters without map_info', missing)


if __name__ == '__main__':
    main()
