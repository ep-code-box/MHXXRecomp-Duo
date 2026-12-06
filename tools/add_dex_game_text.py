#!/usr/bin/env python3
"""Adds what the companion reads from the game's own text to dex_field.json.

- itemNames: every item's name as the active patch shows it (from dex_equipment.json)
- prepItemIds: the ids of the hunting tools the quest briefing counts in the pouch (from itemData_jpn.gmd)
- questMonsters / questMonsterSource: a quest's monsters as its goal and "other monsters" text name them, ahead of
  the MHGU database's list (kept, and labelled, where the text names none)
- each monster's "icon": its place in the game's monster names, which is its icon's in the icon sheets (the
  weakness window's)

    tools/add_dex_game_text.py --romfs game/romfs --quests dex_quests.json --equipment dex_equipment.json \\
        --input dex_field.json --output dex_field.json
"""
import argparse
import json
import os
import sys
import unicodedata
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_dex_data import strings  # noqa: E402
from mtarc import Arc  # noqa: E402

PREP = {'마비덫': 'シビレ罠', '구멍함정': '落とし穴', '섬광구슬': '閃光玉', '음폭탄': '音爆弾', '포획용 마취구슬': '捕獲用麻酔玉',
        '페인트볼': 'ペイントボール'}


def norm(s):
    return unicodedata.normalize('NFKC', s).replace('靭', '靱').replace(' ', '').replace('\n', '')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for k in ('romfs', 'quests', 'equipment', 'input', 'output'):
        ap.add_argument('--' + k, type=Path, required=True)
    a = ap.parse_args()
    data = json.loads(a.input.read_text(encoding='utf-8'))
    equipment = json.loads(a.equipment.read_text(encoding='utf-8'))
    quests = json.loads(a.quests.read_text(encoding='utf-8'))
    data['itemNames'] = {str(i['id']): i['name'] for i in equipment['items']}
    original = strings((a.romfs / 'nativeNX/table/itemData_jpn.gmd').read_bytes())[::2]
    data['prepItemIds'] = {ko: original.index(jp) for ko, jp in PREP.items() if jp in original}
    data['questMonsterSource'] = {}
    ordered = sorted(data['monsters'], key=lambda m: -len(m['name']))
    for q in quests['quests']:
        found = []
        for segment in (q.get('goal', ''), q.get('others', '')):
            words = norm(segment)
            for m in ordered:
                name = norm(m['name'])
                if name and name in words:
                    if m['id'] not in found:
                        found.append(m['id'])
                    words = words.replace(name, ' ')
        if found:
            data['questMonsters'][str(q['id'])] = found
            data['questMonsterSource'][str(q['id'])] = 'MHXX 목표·출현 텍스트'
        elif str(q['id']) in data['questMonsters']:
            data['questMonsterSource'][str(q['id'])] = 'MHGU 참고'
    # (HD_cmn_micon00/01, seven a row, in the order of the game's monster names)
    arc = Arc.open(str(a.romfs / 'nativeNX/arc/resident.arc'))
    member = next(e for e in arc.entries if e['name'] == 'GUI\\06_msg\\monsterName_jpn')
    names = (y.decode('utf-8', 'ignore') for y in arc.read(member).split(b'\0') if y)
    icon = {}
    for i, n in enumerate(n for n in names if any('\u30a0' <= c <= '\u30ff' for c in n)):
        icon.setdefault(n, i)
    for m in data['monsters']:
        if m.get('jp') in icon:
            m['icon'] = icon[m['jp']]
    a.output.write_text(json.dumps(data, ensure_ascii=False, separators=(',', ':')) + '\n', encoding='utf-8')
    print('items', len(data['itemNames']), 'tools', len(data['prepItemIds']),
          'quests from game text', sum(1 for v in data['questMonsterSource'].values() if v.startswith('MHXX')))


if __name__ == '__main__':
    main()
