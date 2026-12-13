#!/usr/bin/env python3
"""Check the generated dex_field.json (not committed: built from the owner's game) for the faults seen on the device:
large monsters missing their head hitzone (two-state rows dropped) and icons pointing at the wrong sheet cell."""
import collections, json, sys
from pathlib import Path
d = json.loads((Path(__file__).resolve().parents[1] / 'android/res/raw/dex_field.json').read_text())
large = [m for m in d['monsters'] if not m.get('small')]
bad = []
for m in large:
    z = m.get('hitzones') or []
    if z and len(z) >= 4 and not any('머리' in p['part'] or '頭' in p.get('partJp', '') for p in z):
        bad.append(f"{m['name']}: 머리 육질 없음")
    if any(any('぀' <= c <= 'ヿ' and c != '・' for c in p['part']) for p in z):
        bad.append(f"{m['name']}: 일본어 부위 이름 {[p['part'] for p in z]}")
    if not 0 <= m.get('icon', -1) <= 140:
        bad.append(f"{m['name']}: 아이콘 없음/범위 밖 {m.get('icon')}")
icons = collections.defaultdict(list)
for m in large:
    if m.get('icon', 41) != 41: icons[m['icon']].append(m['name'])
bad += [f'아이콘 {i} 중복: {n}' for i, n in icons.items() if len(n) > 1]
print('\n'.join(bad) or 'ok'); sys.exit(1 if bad else 0)
