"""The title's speaker button, drawn pixel by pixel in the screen's own pixels: a round green
button with sound waves (all sound), an amber one with one wave (effects only, no music) and a
red one with an X (muted). The speaker faces left and
tips down a little. Writes src/speaker.h. Usage: speaker.py REPO_DIR"""
import math, os, sys
L = 25  # pixels across

def glyph(mode):
    pts = set()
    for c in (5, 6, 7):                                     # the box
        for r in range(4, 8): pts.add((c, r))
    for c, (a, b) in {4: (3, 8), 3: (2, 9), 2: (1, 10)}.items():   # the cone, opening left
        for r in range(a, b + 1): pts.add((c, r))
    if mode < 2:                                            # one wave, two with the music
        for r in range(4, 8): pts.add((0, r))
    if mode == 0:
        for r in range(3, 9): pts.add((-2, r))
        pts |= {(-1, 2), (-1, 9)}
    pts = {(c, r + (7 - c) // 4) for c, r in pts}           # tip: the cone end dips
    if mode == 2:
        for k in range(-2, 3): pts |= {(-2 + k, 7 + k), (-2 + k, 7 - k)}
    return pts

def icon(mode):
    ring, inner, hi, lo, sh = [((112, 190, 56), (80, 146, 42), (168, 228, 98), (50, 98, 28), (44, 88, 26)),
                               ((236, 168, 40), (200, 128, 24), (255, 214, 110), (130, 78, 10), (118, 70, 8)),
                               ((232, 44, 48), (176, 30, 40), (255, 124, 112), (116, 16, 24), (104, 16, 24))][mode]
    px = [[None] * L for _ in range(L)]
    c = (L - 1) / 2
    for y in range(L):
        for x in range(L):
            dx, dy = x - c, y - c
            r = math.hypot(dx, dy)
            if r <= c - 0.6:
                col = ring if r > c - 3.3 else inner
                if r > c - 3.3 and dx + dy < -c * 0.8: col = hi
                if r > c - 3.3 and dx + dy > c * 0.8: col = lo
                px[y][x] = col
            elif r <= c + 0.5:
                px[y][x] = (10, 10, 20)
    g = glyph(mode)
    cs = [p[0] for p in g]; rs = [p[1] for p in g]
    ox = round(c - (min(cs) + max(cs)) / 2); oy = round(c - (min(rs) + max(rs)) / 2)
    for cc, rr in g:
        if (cc + 1, rr + 1) not in g: px[rr + oy + 1][cc + ox + 1] = sh
    for cc, rr in g: px[rr + oy][cc + ox] = (255, 255, 255)
    return [0 if p is None else 0xff000000 | p[0] << 16 | p[1] << 8 | p[2] for row in px for p in row]

out = ["/* made by tools/speaker.py */", f"#define SPK_D {L}"]
for mode, name in ((0, "spk_on_px"), (1, "spk_fx_px"), (2, "spk_off_px")):
    out.append(f"static const unsigned {name}[{L * L}] = {{" + ",".join(hex(v) for v in icon(mode)) + "};")
open(os.path.join(sys.argv[1], "src", "speaker.h"), "w").write("\n".join(out) + "\n")
