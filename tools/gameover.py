"""The GAME OVER sign: a dark blue panel, a tilted neon skull in its top-left corner and GAME / OVER
in the title's lettering, glowing red. Returns an RGBA image at screen resolution."""

import math, random
from PIL import Image, ImageDraw, ImageFilter, ImageChops

S = 4                      # supersampling
BOX_W, BOX_H = 300, 236    # the panel, screen pixels
M = 12                     # margin for glow outside the panel
W, H = BOX_W + 2 * M, BOX_H + 2 * M

def arc_pts(cx, cy, rx, ry, t0, t1, n=40):
    return [(cx + rx * math.cos(math.radians(t0 + (t1 - t0) * i / n)),
             cy - ry * math.sin(math.radians(t0 + (t1 - t0) * i / n))) for i in range(n + 1)]

# thin neon letters on a 4 x 6 grid
LET = {
    'G': [arc_pts(2, 3, 2, 3, 42, 360), [(4, 3), (2.3, 3)]],
    'A': [[(0, 6), (2, 0), (4, 6)], [(0.7, 4), (3.3, 4)]],
    'M': [[(0, 6), (0, 0), (2, 3.6), (4, 0), (4, 6)]],
    'E': [[(3.8, 0), (0, 0), (0, 6), (3.8, 6)], [(0, 3), (3.2, 3)]],
    'O': [arc_pts(2, 3, 2, 3, 0, 360)],
    'V': [[(0, 0), (2, 6), (4, 0)]],
    'R': [[(0, 6), (0, 0), (2.6, 0)] + arc_pts(2.6, 1.6, 1.4, 1.6, 90, -90)[1:] + [(0, 3.2)], [(2.1, 3.2), (4, 6)]],
}

def strokes_to_layer(strokes, width):
    img = Image.new('L', (W * S, H * S), 0)
    d = ImageDraw.Draw(img)
    for pts in strokes:
        p = [(x * S, y * S) for x, y in pts]
        d.line(p, fill=255, width=int(width * S), joint='curve')
        r = width * S / 2
        for x, y in (p[0], p[-1]):
            d.ellipse((x - r, y - r, x + r, y + r), fill=255)
    return img.resize((W, H), Image.LANCZOS)

def word_strokes(word, x0, y0, u, gap):
    out, x = [], x0
    for ch in word:
        for st in LET[ch]:
            out.append([(x + px * u, y0 + py * u) for px, py in st])
        x += 4 * u + gap
    return out

def skull_strokes(cx, cy, size, tilt):
    """outline strokes, eye strokes; skull drawn in a 100-unit box, rotated by tilt degrees (anticlockwise)"""
    k = size / 100.0
    a = math.radians(tilt)
    def tr(pts):
        o = []
        for x, y in pts:
            x, y = (x - 50) * k, (y - 52) * k
            o.append((cx + x * math.cos(a) + y * math.sin(a), cy - x * math.sin(a) + y * math.cos(a)))
        return o
    # cranium: from lower right round the top to lower left, a small gap near the top right
    head = arc_pts(50, 42, 36, 36, -58, 48, 30)        # lower right up to the gap near the top right
    head2 = arc_pts(50, 42, 36, 36, 64, 238, 50)       # over the top and down to the lower left
    jaw = [head2[-1], (31, 92), (69, 92), head[0]]
    teeth = [[(41, 78), (41, 92)], [(50, 78), (50, 92)], [(59, 78), (59, 92)]]
    nose = [(50, 56), (45.5, 64.5), (54.5, 64.5), (50, 56)]
    white = [tr(head), tr(jaw), tr(head2)] + [tr(t) for t in teeth] + [tr(nose)]
    eyes = [tr(arc_pts(36, 46, 8.5, 8.5, 0, 360)), tr(arc_pts(64, 46, 8.5, 8.5, 0, 360))]
    return white, eyes

def neon(base, strokes, core, colour, width):
    """add a neon tube: wide soft glow, a coloured tube and a pale core"""
    tube = strokes_to_layer(strokes, width)
    corel = strokes_to_layer(strokes, width * 0.45)
    small = tube.resize((W // 2, H // 2), Image.BILINEAR)
    glow_far = small.filter(ImageFilter.GaussianBlur(6)).resize((W, H), Image.BILINEAR)
    glow_near = tube.filter(ImageFilter.GaussianBlur(2.2))
    for layer, col, gain in ((glow_far, colour, 1.6), (glow_near, colour, 1.3), (tube, colour, 1.0), (corel, core, 1.0)):
        add = Image.new('RGBA', (W, H), col + (0,))
        add.putalpha(layer.point(lambda v: min(255, int(v * gain))))
        base.alpha_composite(add)

def render():
    img = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    # a plain dark blue panel, a little lighter in the middle
    wall = Image.new('RGBA', (BOX_W, BOX_H), (14, 20, 58, 255))
    vg = Image.new('L', (BOX_W, BOX_H), 0)
    ImageDraw.Draw(vg).ellipse((-40, -30, BOX_W + 40, BOX_H + 30), fill=255)
    vg = vg.filter(ImageFilter.GaussianBlur(28))
    wall = Image.composite(wall, Image.new('RGBA', (BOX_W, BOX_H), (6, 8, 26, 255)), vg)
    wall.putalpha(240)
    d = ImageDraw.Draw(wall)
    d.rectangle((0, 0, BOX_W - 1, BOX_H - 1), outline=(70, 86, 160, 255))
    d.rectangle((1, 1, BOX_W - 2, BOX_H - 2), outline=(4, 5, 14, 255))
    img.alpha_composite(wall, (M, M))
    # skull, top-left corner, leaning a little
    white, eyes = skull_strokes(M + 78, M + 84, 142, 14)
    neon(img, white, (255, 255, 255), (190, 205, 255), 3.0)
    neon(img, eyes, (255, 200, 180), (255, 50, 30), 3.0)
    # GAME / OVER, right of the skull: the title's lettering, hot red, glowing
    from title2 import render as letters
    RED = [(0, (255, 236, 226)), (0.22, (255, 150, 120)), (0.5, (255, 60, 40)), (0.8, (214, 18, 14)), (1, (130, 0, 6))]
    words = [letters(w, h=21, stops=RED, rim=(60, 0, 4, 255)) for w in ('GAME', 'OVER')]
    words = [wd.resize((wd.width * 2, wd.height * 2), Image.NEAREST) for wd in words]
    area_x0, area_x1 = M + 150, M + BOX_W - 6
    y = M + 12
    for wd in words:
        x = (area_x0 + area_x1 - wd.width) // 2
        glow = Image.new('L', (W, H), 0)
        glow.paste(wd.getchannel('A'), (x, y))
        for rad, gain in ((10, 1.3), (4, 1.0)):
            g = glow.resize((W // 2, H // 2), Image.BILINEAR).filter(ImageFilter.GaussianBlur(rad / 2)).resize((W, H), Image.BILINEAR)
            layer = Image.new('RGBA', (W, H), (255, 30, 16, 0))
            layer.putalpha(g.point(lambda v: min(255, int(v * gain))))
            img.alpha_composite(layer)
        img.alpha_composite(wd, (x, y))
        y += wd.height + 8
    return img

if __name__ == '__main__':
    import sys
    im = render()
    bg = Image.new('RGBA', im.size, (30, 60, 30, 255))
    bg.alpha_composite(im)
    bg.resize((im.width * 2, im.height * 2), Image.NEAREST).save(sys.argv[1] if len(sys.argv) > 1 else '/tmp/go.png')
