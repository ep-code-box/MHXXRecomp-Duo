"""MHGU Recomp commits -> the MHGU 1.4.0 addresses they add, at their MHXX 1.5.1 places, as a markdown table.

  tools/venv/bin/python tools/personal/gu_port_map.py <commit>... > docs/personal/mhgu-port-map.md

Per address (main, runtime addresses at 0x200000): its name and note from the line that adds it, the MHXX address
through runtime/game/gu2xx.h (code both games share, matched instruction by instruction), the word there, and the
evidence: a tools/gen.py patch's expected word compared, a call (BL) or return address (the BL before it) with its
target, mapped as well. Addresses outside the shared code (globals, import stubs, code MHXX changed) are listed for
finding by hand. Our own tree's runtime/game/addr.h and tools/gen.py are searched for the GU address already ported."""
import bisect, re, struct, subprocess, sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
from nso import Nso

BASE = 0x200000
R = sorted(tuple(int(x, 16) for x in m) for m in re.findall(r'\{0x([0-9a-f]+),0x([0-9a-f]+),0x([0-9a-f]+)\}', open('runtime/game/gu2xx.h').read()))
G = [r[0] for r in R]
X = Nso('game/exefs/main'); IMG = bytes(X.image); TEXT_END = BASE + (X.text[1] & ~3)
WORDS = struct.unpack_from(f'<{len(IMG)//4}I', IMG)
OURS = open('runtime/game/addr.h').read() + open('tools/gen.py').read() + ''.join(
    open(os.path.join('runtime/hle', f)).read() for f in os.listdir('runtime/hle') if f.endswith('.c'))

def xx(gu):
    if gu >= TEXT_END: return None  # (gu2xx.h: code only here; its data ranges are for plugins)
    o = gu - BASE; i = bisect.bisect_right(G, o) - 1
    if i < 0: return None
    g, x, n = R[i]
    return x + (o - g) + BASE if o < g + n else None

def word(a): return struct.unpack_from('<I', IMG, a - BASE)[0] if BASE <= a < BASE + len(IMG) - 4 else None

def bl(a):
    w = word(a)
    if w is None or (w >> 24) & 0xF not in (0xB,) or w >> 28 == 0xF: return None
    off = w & 0xFFFFFF
    if off & 0x800000: off -= 1 << 24
    return a + 8 + off * 4

def rot_imm(w):
    v, r = w & 0xFF, ((w >> 8) & 0xF) * 2
    return ((v >> r) | (v << (32 - r))) & 0xFFFFFFFF

RELOC_AT = {r[0]: r for r in X.relocs}
def plt_symbol(a):
    """An import stub (add ip, pc, #; add ip, ip, #; ldr pc, [ip, #]!) -> the symbol its GOT slot is bound to."""
    w0, w1, w2 = word(a), word(a + 4), word(a + 8)
    if None in (w0, w1, w2) or w0 & 0xFFFFF000 != 0xE28FC000 or w1 & 0xFFFFF000 != 0xE28CC000 or w2 & 0xFFFFF000 != 0xE5BCF000:
        return None
    slot = a + 8 + rot_imm(w0) + rot_imm(w1) + (w2 & 0xFFF)
    r = RELOC_AT.get(slot - BASE)
    return X.syms[r[2]][0] if r and r[2] < len(X.syms) else None

def git(*a): return subprocess.run(['git', *a], capture_output=True, text=True, errors='replace').stdout.replace('\r', '')

def find_ported(gu):
    """Where our tree already names this GU address (`GU 0x...` / `GU 1.4.0: 0x...`), and the MHXX value on that line."""
    for line in OURS.splitlines():
        if re.search(rf'GU[^0-9a-fx]*(?:1\.4\.0: )?0x{gu:x}\b', line):
            d = re.match(r'\s*#define\s+(\w+)\s+0x([0-9a-f]+)u?', line)
            if d: return f'{d[1]} = 0x{d[2]}' + (' (값 0: 아직 없음)' if int(d[2], 16) == 0 else '')
            g = re.search(r"\('main', 0x([0-9a-f]+)\)", line)
            if g: return f'gen.py MHXX_PATCHES 0x{g[1]}'
            return line.strip()[:80]
    return None

ADDR = re.compile(r'\b0x([0-9a-fA-F]{6,8})u?\b')
VT_SHIFTS, VT_ROWS = [], []

def funcs_of(text):
    return {int(x, 16) for x in re.findall(r'0x([0-9a-f]{6,7})\b', text) if BASE <= int(x, 16) < 0x15e0000}

def rows(commit):
    subj = git('log', '-1', '--format=%s', commit).strip()
    diff = git('show', '--format=', commit, '--', 'runtime/hle', 'runtime/game', 'tools/gen.py', 'runtime/hle.h')
    seen = {}
    for line in diff.splitlines():
        if not line.startswith('+') or line.startswith('+++'): continue
        for m in ADDR.finditer(line):
            a = int(m.group(1), 16)
            if not (BASE <= a < 0x2400000) or a in seen or re.search(r'MAGIC|"', line[:m.start()+1][-40:]) : continue
            seen[a] = line[1:].strip()
    global diff_all
    diff_all = diff
    out = []
    calls, mapped_targets = set(), set()
    for a in seen:
        m = xx(a)
        if m is None: continue
        mapped_targets.add(m)
        for q in (m, m - 4):
            t = bl(q)
            if t: calls.add(t)
    for a, line in sorted(seen.items(), key=lambda kv: kv[0] >= 0x15e0000):
        name = (re.search(r'#define\s+(\w+)', line) or re.search(r'\b(\w+)\s*=\s*0x', line) or [None, ''])[1]
        note = re.sub(r'\s+', ' ', line.split('//', 1)[1]).strip() if '//' in line else ''
        exp = re.search(rf'0x{a:x}\)?\s*:\s*\(\s*0x([0-9a-fA-F]{{8}})', line, re.I)
        m = xx(a)
        ev, st = '', '찾아야 함'
        if m is not None:
            w = word(m); st = '대응표'
            if exp:
                ev = f'기대 {int(exp.group(1),16):#010x} ' + ('일치' if w == int(exp.group(1), 16) else '**불일치**')
                st = '확인' if w == int(exp.group(1), 16) else '확인 필요'
            elif bl(m) is not None:
                t = bl(m); ev = f'bl {t:#x}'
            elif bl(m - 4) is not None:
                ev = f'복귀 주소 (bl {bl(m-4):#x})'
            else:
                ev = f'word {w:#010x}'
        elif re.search(r'import|stub', line, re.I):
            ev = 'import 스텁'
            c = sorted(set(t for t in calls if t >= 0x15e0000 and t not in mapped_targets))
            if c:
                ev += ' · 같은 커밋의 호출 자리가 부르는 MHXX 스텁 ' + ', '.join(f'`{t:#x}` ({plt_symbol(t) or "?"})' for t in c); st = '후보'
                want = re.search(r'(nn::\w+(?:::\w+)+)', line)
                hit = [t for t in c if want and plt_symbol(t) and all(p in plt_symbol(t) for p in want[1].split('::')[1:])]
                if len(hit) == 1: m = hit[0]; st = '확인(import 심볼)'
        elif a >= TEXT_END:
            ev = '데이터(전역·vtable)'
            vt = re.search(rf'vtable 0x{a:x} slot (\d+)', line) or re.search(rf'vtable 0x{a:x}[^,;]*?slot (\d+)', diff_all)
            fn = re.search(r'update is vtable slot \d+, 0x([0-9a-f]+)|update 0x([0-9a-f]+)|\(uShell\w+; its update is vtable slot \d+, 0x([0-9a-f]+)', diff_all)
            if vt:
                slot = int(vt[1]); cands = []
                for f in funcs_of(diff_all):
                    mf = xx(f)
                    if mf is None: continue
                    for v in (mf, mf - BASE):
                        cands += [(BASE + i * 4 - slot * 4, f, mf) for i, w in enumerate(WORDS) if w == v and BASE + i * 4 >= TEXT_END]
                if cands:
                    VT_SHIFTS.extend(c - a for c, f, mf in set(cands))
                    VT_ROWS.append((commit, a, sorted(set(cands))))
                if cands: ev += f' · slot {slot} 후보: ' + ', '.join(f'`{c:#x}` (GU 함수 {f:#x} = MHXX {mf:#x})' for c, f, mf in sorted(set(cands))[:3]); st = '후보'
        elif a >= TEXT_END - 0x10000:
            ev = 'import 스텁'
        if m is None and a < TEXT_END and a >= 0x15e0000:
            ev = 'import 스텁'
            c = sorted(set(t for t in calls if t >= 0x15e0000 and t not in mapped_targets))
            if c: ev += ' · 같은 커밋의 호출 자리가 부르는 MHXX 스텁 ' + ', '.join(f'`{t:#x}`' for t in c); st = '후보'
        p = find_ported(a)
        if p: st = '포트에 있음' if '값 0' not in p else '자리만 있음'; ev = (ev + ' · ' if ev else '') + '`' + p.replace('|', '/')[:80] + '`'
        out.append((a, name, note, m, ev, st))
    return subj, out

import io, contextlib, collections
buf = io.StringIO()
_print = print
def print(*a, **k): _print(*a, file=buf, **k)
print('# MHGU Recomp → MHXX 주소 대응표\n')
print('MHGU Recomp 커밋이 쓰는 MHGU 1.4.0 주소와 MHXX 1.5.1 주소. `tools/personal/gu_port_map.py`로 만든다(같은 커밋 목록으로 다시 돌리면 갱신).')
print('주소는 실행 주소(main = 0x200000). "대응표" = `runtime/game/gu2xx.h`(두 게임에서 명령어가 같은 코드 범위)로 옮긴 값, "확인" = gen.py 패치의 기대 명령어까지 같음, "찾아야 함" = 공유 코드 밖(전역 변수, import, MHXX에서 바뀐 코드).\n')
for c in sys.argv[1:]:
    subj, rs = rows(c)
    print(f'## {c} — {subj}\n')
    if not rs: print('(주소 없음: 런타임만)\n'); continue
    print('| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |\n|---|---|---|---|---|---|')
    for a, name, note, m, ev, st in sorted(rs):
        print(f'| `{a:#x}` | {name or ""} | {f"`{m:#x}`" if m else "—"} | {ev} | {st} | {note[:90].replace("|","/")} |')
    print()

out = buf.getvalue()
if VT_SHIFTS:
    shift, n = collections.Counter(VT_SHIFTS).most_common(1)[0]
    for commit, a, cands in VT_ROWS:
        pick = [c for c, f, mf in cands if c - a == shift]
        if pick:
            out = re.sub(rf'(\| `{a:#x}` \|[^|]*\| )— \|([^|]*)\| 후보 \|', lambda m: f'{m[1]}`{pick[0]:#x}` |{m[2]}| 확인(vtable, 이동 {shift:+#x}) |', out)
_print(out, end='')
