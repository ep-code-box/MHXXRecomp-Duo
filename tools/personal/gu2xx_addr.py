"""MHGU 1.4.0 recomp address -> MHXX 1.5.1 recomp address, via runtime/game/gu2xx.h, and the word there.
  python3 tools/personal/gu2xx_addr.py 0xdbcd34 [0xEXPECTED] ...   (an address alone, or address:expected)"""
import re, struct, sys, bisect, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
from nso import Nso
R = [tuple(int(x, 16) for x in m) for m in re.findall(r'\{0x([0-9a-f]+),0x([0-9a-f]+),0x([0-9a-f]+)\}', open('runtime/game/gu2xx.h').read())]
R.sort(); G = [r[0] for r in R]
X = Nso('game/exefs/main')
BASE = 0x200000
def xx(gu):
    o = gu - BASE; i = bisect.bisect_right(G, o) - 1
    if i < 0: return None
    g, x, n = R[i]
    return x + (o - g) + BASE if o < g + n else None
def word(a): return struct.unpack_from('<I', bytes(X.image), a - BASE)[0]
for arg in sys.argv[1:]:
    a, _, e = arg.partition(':'); a = int(a, 16); m = xx(a)
    if m is None: print(f'{a:#x} -> (없음: 같은 코드 범위 밖)'); continue
    w = word(m)
    ok = '' if not e else ('  일치' if w == int(e, 16) else f'  불일치(기대 {int(e,16):#010x})')
    print(f'{a:#x} -> {m:#x}  word {w:#010x}{ok}')
