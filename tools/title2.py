"""AIRHEAD! in a blocky Halcoru-like style: tall heavy strokes, 45-degree corner cuts, letters bouncing
off the baseline, shaded gold like before."""
from PIL import Image, ImageDraw

def cr(x0, y0, x1, y1, c=0.0, corners='tl tr br bl'):
    """a rectangle with chamfered corners"""
    k = corners.split()
    p = []
    p += [(x0, y0 + c), (x0 + c, y0)] if 'tl' in k else [(x0, y0)]
    p += [(x1 - c, y0), (x1, y0 + c)] if 'tr' in k else [(x1, y0)]
    p += [(x1, y1 - c), (x1 - c, y1)] if 'br' in k else [(x1, y1)]
    p += [(x0 + c, y1), (x0, y1 - c)] if 'bl' in k else [(x0, y1)]
    return p

# each letter: width, [(fill polygon)], [(hole polygon)]  -- units, cap height 10
L = {
 'A': (8, [[(0, 10.6), (0, 2.2), (2.2, 0), (5.8, 0), (8, 2.2), (8, 10)]],
          [cr(2.6, 2.6, 5.4, 5, 0.6, 'tl tr'), [(2.6, 7.4), (5.4, 7.4), (5.4, 10.7), (2.6, 10.7)]]),
 'I': (3, [cr(0, -0.4, 3, 10, 0.8, 'tl br')], []),
 'R': (8.6, [[(0, 0), (5.8, 0), (8, 2.2), (8, 5), (6.6, 6.4), (8.6, 11.2), (5.6, 11.2), (4.2, 7.2), (3, 7.2), (3, 10), (0, 10)]],
          [cr(2.6, 2.4, 5.6, 4.7, 0.5, 'tr br')]),
 'H': (8, [cr(0, -0.8, 3, 10, 0.9, 'tl'), cr(5, 0, 8, 10.6, 0.9, 'br'), [(3, 4), (5, 3.6), (5, 6.2), (3, 6.6)]], []),
 'E': (7, [cr(0, 0, 3, 10, 0.8, 'tl bl'), cr(3, 0, 7, 2.6, 0.9, 'tr'), [(3, 4.2), (6.2, 4.0), (6.2, 6.2), (3, 6.4)], cr(3, 7.4, 7.2, 10, 0.9, 'br')], []),
 'D': (8, [[(0, 0), (5.6, 0), (8, 2.4), (8, 7.6), (5.6, 10), (0, 10)]],
          [[(2.6, 2.6), (4.8, 2.6), (5.5, 3.3), (5.5, 6.7), (4.8, 7.4), (2.6, 7.4)]]),
 'G': (8, [[(0, 2.2), (2.2, 0), (5.8, 0), (8, 2.2), (8, 3.4), (5.2, 3.4), (5.2, 2.6), (2.6, 2.6), (2.6, 7.4), (5.2, 7.4),
             (5.2, 6.4), (4.2, 6.4), (4.2, 4.4), (8, 4.4), (8, 10.4), (2.2, 10.4), (0, 8.2)]], []),
 'M': (10, [[(0, 10.5), (0, 0), (3, 0), (5, 3.4), (7, 0), (10, 0), (10, 10), (7.2, 10), (7.2, 5), (5, 8), (2.8, 5), (2.8, 10.5)]], []),
 'O': (8, [cr(0, 0, 8, 10, 2.2)], [cr(2.6, 2.6, 5.4, 7.4, 0.6)]),
 'V': (8, [[(0, -0.5), (2.8, -0.5), (4, 6.2), (5.2, 0), (8, 0), (8, 1.2), (5.6, 10.2), (2.4, 10.2), (0, 1)]], []),
 '!': (3, [[(0, -0.6), (3, -0.6), (2.4, 7), (0.6, 7)], cr(0.3, 8, 2.7, 10, 0.6)], []),
}
BOUNCE = [0.5, -0.5, 0.3, -0.6, 0.4, -0.3, 0.5, -0.4]
TILT = [-2, 2, -1, 1.5, -2, 1, -1.5, 3]

def render(word, h=30, stops=None, rim=(40, 14, 4, 255)):
    hs = 8; u = h * hs / 10.0; gap = 1.5; XS = 0.8
    tot = sum(L[c][0] * XS for c in word) + gap * (len(word) - 1) + 2
    W, H = int(tot * u), int(14 * u)
    oy = 1.8 * u
    big = Image.new('L', (W, H), 0)
    x = u
    for i, c in enumerate(word):
        w, fills, holes = L[c]
        lay = Image.new('L', (W, H), 0); d = ImageDraw.Draw(lay)
        tr = lambda poly: [(x + px * XS * u, oy + (py + BOUNCE[i % 8]) * u) for px, py in poly]
        for p in fills: d.polygon(tr(p), fill=255)
        for p in holes: d.polygon(tr(p), fill=0)
        cx, cy = x + w * XS * u / 2, oy + 5 * u
        lay = lay.rotate(TILT[i % 8], resample=Image.BICUBIC, center=(cx, cy))
        big = Image.fromarray(__import__('numpy').maximum(__import__('numpy').array(big), __import__('numpy').array(lay)))
        x += (w * XS + gap) * u
    small = big.resize((W // hs, H // hs), Image.LANCZOS).point(lambda v: 255 if v > 110 else 0)
    m = small.load(); w_, h_ = small.size
    out = Image.new('RGBA', small.size, (0, 0, 0, 0)); o = out.load()
    top = int(oy / hs) - 2; hh = h + 4
    stops = stops or [(0, (255, 255, 235)), (0.25, (255, 236, 90)), (0.55, (250, 190, 30)), (0.8, (232, 120, 16)), (1, (170, 70, 8))]
    def grad(t):
        t = max(0, min(1, t))
        for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
            if t <= t1:
                f = (t - t0) / (t1 - t0); return tuple(int(c0[i] + (c1[i] - c0[i]) * f) for i in range(3))
    def e(X, Y): return not (0 <= X < w_ and 0 <= Y < h_) or not m[X, Y]
    for y in range(h_):
        for x in range(w_):
            if m[x, y]:
                c = grad((y - top) / hh)
                if e(x - 1, y) or e(x, y - 1): c = tuple(min(255, int(v * 0.35 + 255 * 0.65)) for v in c)
                elif e(x + 1, y) or e(x, y + 1) or e(x + 1, y + 1): c = tuple(int(v * 0.62) for v in c)
                o[x, y] = c + (255,)
            elif not e(x - 1, y) or not e(x + 1, y) or not e(x, y - 1) or not e(x, y + 1) or not e(x - 1, y - 1) or not e(x + 1, y + 1):
                o[x, y] = rim   # a dark rim so it reads on the stars
    return out.crop(out.getbbox())

if __name__ == '__main__':
    t = render('AIRHEAD!', h=24)
    print(t.size)
    bg = Image.new('RGBA', t.size, (0, 0, 0, 255)); bg.alpha_composite(t)
    bg.resize((t.width * 4, t.height * 4), Image.NEAREST).save('/tmp/title2.png')
