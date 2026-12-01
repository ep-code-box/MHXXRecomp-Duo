#!/usr/bin/env python3
"""Hunting-area maps for the lower-screen companion (android/res/raw/dex_maps.json).

Reads the player's own copy of the game: every stage's overview map texture
(arc/stage/map_com/mNN.arc: GUI\\99_texture\\map\\HD_map_NNdn_BM_NOMIP) is decoded with
build/mhxx-texextract, and the area numbers drawn on it are found: the digits are read with
glyph templates taken from the game's own font as drawn on these maps (white with an outline,
light grey on the desert and jungle). Stage NN is the companion's location id NN (night
variants 101-104 share the day map).

Only the number positions are kept, not the area patches: the patches' colours and the
dotted paths between them make their shapes unreliable to separate (a wrong tint would send
the player to the wrong area), while every number is matched exactly.

The JSON keeps each map's PNG (base64) and each area number's box, so the companion can
mark areas (monster start / roaming / rest, gathering) on the map.
Generated from game data: never commit the output.

    tools/build_dex_maps.py --romfs game/romfs --output android/res/raw/dex_maps.json [--sheet preview.png]
"""
import argparse
import base64
import io
import json
import os
import subprocess
import sys
import tempfile

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# The digits of the first map (m01, 古代林: areas 1-11 and the camp), by each shape's top-left pixel.
# Their bitmaps become the templates for every map.
M01_LABELS = {(176, 8): '5', (14, 10): '6', (232, 46): '8', (6, 68): '1', (162, 74): '4', (72, 126): '2',
              (206, 132): '7', (236, 152): '9', (100, 180): '3', (230, 212): '1', (244, 212): '1',
              (130, 228): '1', (142, 228): '0', (20, 172): 'camp'}


def is_light(p):
    return p[3] > 200 and min(p[:3]) > 195 and max(p[:3]) - min(p[:3]) < 16


def components(im, test):
    """4-connected groups of pixels whose colour passes test."""
    w, h = im.size
    px = im.load()
    seen = bytearray(w * h)
    out = []
    for y in range(h):
        for x in range(w):
            if seen[y * w + x] or not test(px[x, y]):
                continue
            seen[y * w + x] = 1
            stack, pts = [(x, y)], []
            while stack:
                a, b = stack.pop()
                pts.append((a, b))
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    c, d = a + dx, b + dy
                    if 0 <= c < w and 0 <= d < h and not seen[d * w + c] and test(px[c, d]):
                        seen[d * w + c] = 1
                        stack.append((c, d))
            out.append(pts)
    return out


def box(pts):
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    return min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1


def bitmap(pts):
    x0, y0, w, h = box(pts)
    s = set(pts)
    return (w, h, ''.join('1' if (x0 + i, y0 + j) in s else '0' for j in range(h) for i in range(w)))


def decode_maps(romfs, texextract):
    with tempfile.TemporaryDirectory() as tmp:
        src = os.path.join(tmp, 'root', 'nativeNX', 'arc', 'stage', 'map_com')
        os.makedirs(src)
        mapdir = os.path.join(romfs, 'nativeNX', 'arc', 'stage', 'map_com')
        for name in sorted(os.listdir(mapdir)):
            if name.endswith('.arc'):
                os.symlink(os.path.abspath(os.path.join(mapdir, name)), os.path.join(src, name))
        out = os.path.join(tmp, 'png')
        subprocess.run([texextract, os.path.join(tmp, 'root'), out], check=True, stdout=subprocess.DEVNULL)
        maps = {}
        for line in open(os.path.join(out, 'index.txt'), encoding='utf-8'):
            parts = line.rstrip('\n').split(' ', 4)
            if len(parts) < 5:
                continue
            key, _size, _kind, _arc, name = parts
            stem = name.rsplit('\\', 1)[-1]
            if stem.startswith('HD_map_') and stem.endswith('dn_BM_NOMIP'):
                im = Image.open(os.path.join(out, key + '.png')).convert('RGBA')
                im.load()
                maps[int(stem[7:9])] = im
        return maps


def templates(m01):
    glyphs = {}
    for pts in components(m01, is_light):
        if len(pts) < 8:
            continue
        x0, y0, _, _ = box(pts)
        label = M01_LABELS.get((x0, y0))
        if label is None:
            raise SystemExit(f'm01: unexpected light shape at {x0},{y0}: not the map this tool knows')
        glyphs[bitmap(pts)] = label
    if set(glyphs.values()) != set('0123456789') | {'camp'}:
        raise SystemExit('m01: not every digit found')
    return glyphs


def read_labels(im, glyphs, stage):
    found, unknown = [], []
    for pts in components(im, is_light):
        if len(pts) < 8:
            continue
        b = box(pts)
        if b[2] > 24 or b[3] > 24:  # light patches (snow, ice, stone areas), not glyphs
            continue
        g = glyphs.get(bitmap(pts))
        (found if g else unknown).append((b, g))
    # a wider 0 than m01's: only ever the 0 of 10, right after a 1 on the same row
    for u in list(unknown):
        b = u[0]
        if b[3] == 20 and any(g == '1' and f[1] == b[1] and 0 <= b[0] - (f[0] + f[2]) <= 6 for f, g in found):
            unknown.remove(u)
            found.append((b, '0'))
    found.sort(key=lambda t: (t[0][1], t[0][0]))
    numbers, camps, used = [], [], set()
    for i, (b, g) in enumerate(found):
        if i in used:
            continue
        if g == 'camp':
            camps.append(list(b))
            continue
        text, (x, y, w, h) = g, b
        for j, (b2, g2) in enumerate(found):  # digits side by side make one number
            if j != i and j not in used and g2 != 'camp' and b2[1] == y and 0 <= b2[0] - (x + w) <= 6:
                text += g2
                used.add(j)
                w = b2[0] + b2[2] - x
        used.add(i)
        numbers.append((int(text), [x, y, w, h]))
    numbered = sorted(n for n, _ in numbers)
    if numbered != list(range(1, len(numbered) + 1)):
        raise SystemExit(f'm{stage:02d}: area numbers {numbered} are not 1..n: a digit was misread')
    if unknown:  # other camp icons and the like
        print(f'm{stage:02d}: light shapes not read as digits (ignored): {[u[0] for u in unknown]}', file=sys.stderr)
    return numbers, camps


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--romfs', required=True)
    ap.add_argument('--output', required=True)
    ap.add_argument('--texextract', default=os.path.join(ROOT, 'build', 'mhxx-texextract'),
                    help='built with sh tools/texextract/build.sh')
    ap.add_argument('--sheet', help='also write a contact sheet with the numbers found, for checking by eye')
    a = ap.parse_args()
    if not os.path.exists(a.texextract):
        raise SystemExit(f'{a.texextract} missing: run sh tools/texextract/build.sh first')
    maps = decode_maps(a.romfs, a.texextract)
    if 1 not in maps:
        raise SystemExit('no m01 map found')
    glyphs = templates(maps[1])
    result, sheet = {}, []
    for stage in sorted(maps):
        im = maps[stage]
        numbers, camps = read_labels(im, glyphs, stage)
        if not numbers:
            continue
        buf = io.BytesIO()
        im.save(buf, 'PNG', optimize=True)
        result[str(stage)] = {'w': im.width, 'h': im.height, 'png': base64.b64encode(buf.getvalue()).decode('ascii'),
                              'camp': camps, 'areas': {str(n): b for n, b in sorted(numbers)}}
        print(f'm{stage:02d}: areas 1-{len(numbers)}, camp {len(camps)}')
        sheet.append((stage, im, numbers))
    with open(a.output, 'w', encoding='utf-8') as f:
        json.dump({'format': 1, 'source': 'game arc/stage/map_com overview maps', 'maps': result}, f,
                  separators=(',', ':'))
    print('maps', len(result), 'bytes', os.path.getsize(a.output))
    if a.sheet:
        from PIL import ImageDraw
        cols, scale = 4, 2
        size = 256 * scale
        rows = (len(sheet) + cols - 1) // cols
        cs = Image.new('RGBA', (cols * size, rows * size), (0, 0, 0, 255))
        for i, (stage, im, numbers) in enumerate(sheet):
            tile = im.resize((im.width * scale, im.height * scale), Image.NEAREST)
            d = ImageDraw.Draw(tile)
            for n, (x, y, w, h) in numbers:
                d.rectangle([x * scale - 2, y * scale - 2, (x + w) * scale + 1, (y + h) * scale + 1], outline=(255, 0, 0, 255), width=2)
                d.text(((x + w) * scale + 3, y * scale), str(n), fill=(255, 255, 0, 255))
            d.text((4, 4), f'm{stage:02d}', fill=(255, 255, 255, 255))
            cs.alpha_composite(tile, ((i % cols) * size, (i // cols) * size))
        cs.save(a.sheet)


if __name__ == '__main__':
    main()
