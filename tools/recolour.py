"""Heroes, second look: each of the user's 12 sprites recoloured to a new main hue, with light on
the top edges, shade on the bottom edges and a dark outline so they stand out over the monster.
Run: python3 -I tools/recolour.py <repo>  (reads assets/spr*.png, writes assets/v2/spr*.png)"""
import sys, os, colorsys
from collections import Counter
from PIL import Image
root = sys.argv[1]
# the new main hue of each hero, in degrees
NEW = [215, 28, 300, 185, 270, 140, 350, 320, 48, 175, 5, 95]
OUTLINE = (16, 10, 26, 255)
def hsv(c): return colorsys.rgb_to_hsv(*(v / 255 for v in c[:3]))
def rgb(h, s, v): return tuple(int(round(x * 255)) for x in colorsys.hsv_to_rgb(h % 1, min(1, s), min(1, v)))
for i in range(12):
    im = Image.open(os.path.join(root, 'assets', f'spr{i}.png')).convert('RGBA')
    w, h = im.size
    px = im.load()
    sat = Counter()
    for y in range(h):
        for x in range(w):
            c = px[x, y]
            if c[3] > 127:
                H, S, V = hsv(c)
                if S > 0.35 and V > 0.25: sat[round(H * 36) % 36] += 1
    main = sat.most_common(1)[0][0] / 36
    shift = NEW[i] / 360 - main
    out = Image.new('RGBA', (w + 2, h + 2), (0, 0, 0, 0))
    o = out.load()
    solid = lambda x, y: 0 <= x < w and 0 <= y < h and px[x, y][3] > 127
    for y in range(h):
        for x in range(w):
            if not solid(x, y): continue
            H, S, V = hsv(px[x, y])
            if S > 0.25 and V > 0.2:
                H += shift
                S = min(1, S * 1.35 + 0.05); V = min(1, V * 1.08)
                if not solid(x, y - 1): V, S = V * 1.18 + 0.06, S * 0.85   # lit from above
                elif not solid(x, y + 1): V *= 0.72                         # shade underneath
            o[x + 1, y + 1] = rgb(H, S, V) + (255,)
    for y in range(h + 2):
        for x in range(w + 2):
            if o[x, y][3]: continue
            if any(0 <= x + dx < w + 2 and 0 <= y + dy < h + 2 and o[x + dx, y + dy][3] == 255 and o[x + dx, y + dy] != OUTLINE
                   for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                o[x, y] = OUTLINE
    out.save(os.path.join(root, 'assets', 'v2', f'spr{i}.png'))
