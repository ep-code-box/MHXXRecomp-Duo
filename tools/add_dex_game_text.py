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
import collections
import json
import os
import sys
import unicodedata
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_dex_data import archive, strings  # noqa: E402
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
    # (HD_cmn_micon00/01, seven a row.) The game's monster names are in the sheets' order only for the first 105 (sheet
    # 0 and sheet 1's first row: checked by eye). After that the names have seven dummies and the sheet another order, so
    # a later monster takes the icon its quests show: questData +214, five bytes, the icon's place + 1 (0: none; above
    # 141: not in these two sheets), a quest with one large monster counting three times.
    arc = Arc.open(str(a.romfs / 'nativeNX/arc/resident.arc'))
    member = next(e for e in arc.entries if e['name'] == 'GUI\\06_msg\\monsterName_jpn')
    icon = {}
    for i, n in enumerate(strings(arc.read(member))[:105]):
        icon.setdefault(n, i)
    small = {m['id'] for m in data['monsters'] if m.get('small')}
    votes = collections.defaultdict(collections.Counter)
    for qid, ids in data['questMonsters'].items():
        path = a.romfs / 'nativeNX/arc/quest' / ('q%07d.arc' % int(qid))
        if not path.exists():
            continue
        qd = archive(path).get('quest\\questData\\questData_%07d' % int(qid))
        if not qd or len(qd) != 249:
            continue
        shown = [x - 1 for x in qd[214:219] if x]
        large = [i for i in ids if i not in small]
        if len(large) != len(shown):
            continue
        for i, ic in zip(large, shown):
            if ic <= 140:
                votes[i][ic] += 3 if len(large) == 1 else 1
    # (no quest shows it: an event monster or a small one) the sheet's cell, found by eye
    seen = {'渾沌に呻くゴア・マガラ': 129, 'コンガ': 130, '大雷光虫': 131, 'アトラル・カ': 139}
    for m in data['monsters']:
        if m.get('jp') in icon:
            m['icon'] = icon[m['jp']]
        elif votes.get(m['id']):
            m['icon'] = votes[m['id']].most_common(1)[0][0]
        elif m.get('jp') in seen:
            m['icon'] = seen[m['jp']]
        elif m.get('jp', '').startswith('ミラボレアス'):
            m['icon'] = 41  # (the game's quests show "?" for it)
        else:
            m.pop('icon', None)
    a.output.write_text(json.dumps(data, ensure_ascii=False, separators=(',', ':')) + '\n', encoding='utf-8')
    print('items', len(data['itemNames']), 'tools', len(data['prepItemIds']),
          'quests from game text', sum(1 for v in data['questMonsterSource'].values() if v.startswith('MHXX')))


if __name__ == '__main__':
    main()
