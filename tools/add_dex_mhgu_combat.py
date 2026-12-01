#!/usr/bin/env python3
"""Adds hit zones and which hunting tools work to dex_field.json, from the MHGU database (MIT,
third_party/mhgu-database): monster_damage (cut / impact / shot / elements / KO per body part) and
monster_weakness (traps, flash, sonic, meat; state "Normal"). MHGU values: the companion labels them so.

    tools/add_dex_mhgu_combat.py --db mhgu.db --input dex_field.json --output dex_field.json
"""
import argparse
import json
import re
import sqlite3

PARTS = {
    'Head': '머리', 'Neck': '목', 'Body': '몸통', 'Torso': '몸통', 'Back': '등', 'Belly': '배', 'Chest': '가슴',
    'Breast': '가슴', 'Tail': '꼬리', 'Tail Base': '꼬리 뿌리', 'Tail Tip': '꼬리 끝', 'Wings': '날개', 'Wing': '날개',
    'Wing Arms': '날개팔', 'Wing Talons': '날개 발톱', 'Wing Talon': '날개 발톱', 'L. Wing Talon': '왼쪽 날개 발톱',
    'R. Wing Talon': '오른쪽 날개 발톱', 'Wing Claws': '날개 발톱', 'Wingclaw': '날개 발톱', 'Wing Blades': '날개 칼날',
    'Wing Flaps': '날개막', 'Legs': '다리', 'Leg': '다리', 'Front Legs': '앞다리', 'Back Legs': '뒷다리',
    'Front Leg': '앞다리', 'L. Front Leg': '왼쪽 앞다리', 'R. Front Leg': '오른쪽 앞다리', 'Left Front Leg': '왼쪽 앞다리',
    'Right Front Leg': '오른쪽 앞다리', 'Left Hind Leg': '왼쪽 뒷다리', 'Right Hind Leg': '오른쪽 뒷다리',
    'Left Legs': '왼쪽 다리', 'Right Legs': '오른쪽 다리', 'Upper Legs': '허벅지', 'Thigh': '허벅지', 'Feet': '발',
    'Arms': '팔', 'Claw': '집게발', 'Claws': '발톱', 'Left Claw': '왼쪽 집게', 'Right Claw': '오른쪽 집게',
    'Horn': '뿔', 'Horns': '뿔', 'Dorsal Horns': '등뿔', 'Fangs': '엄니', 'Mouth': '입', 'Nose': '코', 'Trunk': '코',
    'Throat': '목구멍', 'Uvula': '목젖', 'Gills': '아가미', 'Fin': '지느러미', 'Mane': '갈기', 'Humps': '혹',
    'Shell': '껍질', 'Softshell': '연한 껍질', 'Shell Flesh': '껍질 속살', 'Stinger': '독침', 'Rear': '엉덩이',
    'Upper Body': '상반신', 'Lower Body': '하반신', 'Blowhole': '분기공', 'Resonating Organs': '공명기관',
    'Weakpoint': '약점', 'Rolling': '구르기', 'Body + Tail': '몸통·꼬리', 'Belly + Hind Legs': '배·뒷다리',
    'Neck + Back': '목·등', 'Neck + Belly': '목·배',
}
STATES = {'Break': '파괴 후', 'Enraged': '분노', 'Fatigue': '피로', 'Fatigued': '피로', 'Charged': '충전',
          'Guarding': '방어', 'Heating': '가열', 'Hot/Break': '가열·파괴', 'Cool': '냉각', 'Ice Armor': '얼음 갑옷',
          'Invisible': '투명', 'Wind Barrier': '바람 장벽', 'Wounded Belly': '배 부상', 'Fished Out': '낚아 올림',
          'No Hide': '외피 없음', 'Mud': '진흙', 'Snow': '눈', 'Virus': '광룡화', 'Virused': '광룡화', 'Red Slime': '붉은 점액',
          'Inflated': '팽창', 'Bubbles': '거품', 'Mucus Covered': '점액', 'Fire Form': '불 형태',
          'Ice/Thunder Form': '얼음·번개 형태', 'Ice': '얼음', 'Rage 1': '분노 1', 'Rage 2': '분노 2', 'Glavenus': '참수도',
          'Skull Shell': '두개골', 'No Shell': '껍질 없음', 'Break Shell': '껍질 파괴'}
TOOLS = [('flash_bomb', '섬광구슬'), ('shock_trap', '마비덫'), ('pitfall_trap', '구멍함정'), ('sonic_bomb', '음폭탄'),
         ('meat', '함정고기')]


def part_name(raw):
    m = re.fullmatch(r'(.+?)(?: \((.+)\))?', raw)
    base, state = m.group(1), m.group(2)
    ko = PARTS.get(base, base)
    return f'{ko} ({STATES.get(state, state)})' if state else ko


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--db', required=True)
    ap.add_argument('--input', required=True)
    ap.add_argument('--output', required=True)
    a = ap.parse_args()
    c = sqlite3.connect(a.db)
    c.row_factory = sqlite3.Row
    field = json.load(open(a.input, encoding='utf-8'))
    zones = tools = 0
    for m in field['monsters']:
        if m.get('small'):
            continue
        rows = c.execute('select * from monster_damage where monster_id=? order by _id', (m['id'],)).fetchall()
        if rows and not m.get('hitzones'):
            m['hitzones'] = [dict(part=part_name(r['body_part']), cut=r['cut'], impact=r['impact'], shot=r['shot'],
                                  fire=r['fire'], water=r['water'], thunder=r['thunder'], ice=r['ice'],
                                  dragon=r['dragon'], ko=r['ko'], source='MHGU') for r in rows]
            zones += 1
        w = c.execute("select * from monster_weakness where monster_id=? and state='Normal'", (m['id'],)).fetchone()
        if w and not m.get('tools'):
            m['tools'] = [dict(name=ko, effect='〇' if w[col] else '×', normal='-', enraged='-', tired='-', source='MHGU')
                          for col, ko in TOOLS]
            tools += 1
    json.dump(field, open(a.output, 'w', encoding='utf-8'), ensure_ascii=False, separators=(',', ':'))
    print('hit zones', zones, 'tool effects', tools)


if __name__ == '__main__':
    main()
