#!/usr/bin/env python3
"""Per quest, which small monsters spawn in which area, from the game's own quest files.

Each quest archive (arc/quest/qNNNNNNN.arc) holds quest\\zako\\emSetList\\z_mXX(d|n)_NNN: "esl\\0", a table of
offsets (one per area, 0 = none), and per area an "ESD\\0" block: u16 count at +8, then 36-byte entries whose
u16 at +0 is 0x1000 + the species' ems number and byte +5 the area. Static quest data (what a guide lists).

The ems numbers' species were worked out from the quests' own monster lists (the game's "other monsters" text
and the hunt goals): every quest naming a species must spawn its number, and intersecting over ~1100 quests
leaves one number each (the rest by elimination); 1-16 come out in the series' long-standing order.

Adds  "questSmall": {"<quest id>": {"<area>": [[dex monster id, count], ...]}}  to dex_field.json.

    tools/import_quest_small_monsters.py --romfs game/romfs --input dex_field.json --output dex_field.json
"""
import argparse
import collections
import glob
import json
import os
import struct
import zlib

EMS = {1: 'アプトノス', 2: 'アプケロス', 3: 'ケルビ', 4: 'モス', 5: 'カンタロス', 6: 'ランゴスタ', 7: 'アイルー', 8: 'メラルー',
       9: 'ランポス', 10: 'ゲネポス', 11: 'イーオス', 12: 'ガレオス', 13: 'ブルファンゴ', 14: 'ポポ', 15: 'ギアノス', 16: 'ガウシカ',
       17: '大雷光虫', 19: 'ガブラス', 20: 'ヤオザミ', 21: 'ガミザミ', 22: 'コンガ', 23: 'ブランゴ', 25: 'リノプロス',
       26: 'ブナハブラ', 27: 'オルタロス', 34: 'ジャギィ', 35: 'ジャギィノス', 39: 'ルドロス', 40: 'ウロコトル', 41: 'ズワロポス',
       42: 'ガーグァ', 44: 'スクアギル', 45: 'クンチュウ', 46: 'マッカォ', 47: 'リモセトス', 48: 'ムーファ'}


def emsetlists(path):
    b = open(path, 'rb').read()
    for i in range(struct.unpack_from('<H', b, 6)[0]):
        o = 12 + 80 * i
        name = b[o:o + 64].split(b'\0')[0].decode('latin1')
        _, comp, size, off = struct.unpack_from('<IIII', b, o + 64)
        if '\\emSetList\\' in name and not name.endswith('z_m00d_000'):
            raw = b[off:off + comp]
            yield name, (raw if comp == size & 0x1FFFFFFF else zlib.decompress(raw))


def parse(d):
    if d[:4] != b'esl\0':
        raise ValueError('not an esl')
    offsets, p = [], 8
    while p + 4 <= len(d):
        offsets.append(struct.unpack_from('<I', d, p)[0])
        p += 4
        used = [x for x in offsets if x]
        if used and p >= min(used):
            break
    areas = collections.defaultdict(collections.Counter)
    for o in offsets:
        if not o:
            continue
        if d[o:o + 4] != b'ESD\0':
            raise ValueError(f'no ESD at {o:#x}')
        q = o + 10
        for _ in range(struct.unpack_from('<H', d, o + 8)[0]):
            areas[d[q + 5]][struct.unpack_from('<H', d, q)[0]] += 1
            q += 36
    return areas


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--romfs', required=True)
    ap.add_argument('--input', required=True)
    ap.add_argument('--output', required=True)
    a = ap.parse_args()
    field = json.load(open(a.input, encoding='utf-8'))
    by_jp = {m['jp']: m['id'] for m in field['monsters'] if m.get('small')}
    missing = [n for n in EMS.values() if n not in by_jp]
    if missing:
        raise SystemExit(f'small monsters not in the dex: {missing}')
    out, unknown, bad = {}, collections.Counter(), 0
    for path in sorted(glob.glob(os.path.join(a.romfs, 'nativeNX', 'arc', 'quest', 'q*.arc'))):
        qid = str(int(os.path.basename(path)[1:8]))
        for _, data in emsetlists(path):
            try:
                areas = parse(data)
            except (ValueError, struct.error):
                bad += 1
                continue
            rows = {}
            for area, counts in sorted(areas.items()):
                row = []
                for em, n in counts.most_common():
                    ems = em - 0x1000
                    if ems in EMS:
                        row.append([by_jp[EMS[ems]], n])
                    else:
                        unknown[ems] += n
                if row and area:
                    rows[str(area)] = row
            if rows:
                out[qid] = rows
    field['questSmall'] = out
    field['questSmallSource'] = 'game quest files: quest\\zako\\emSetList'
    json.dump(field, open(a.output, 'w', encoding='utf-8'), ensure_ascii=False, separators=(',', ':'))
    print('quests', len(out), 'unreadable', bad, 'spawns of unnamed ems numbers', dict(unknown))


if __name__ == '__main__':
    main()
