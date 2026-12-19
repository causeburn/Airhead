"""The heroes' name tags for the title screen: a "Hi my name is" sticker, red band, white card,
the name in Pixuf, tilted. RGBA at screen resolution."""
import json, os
from PIL import Image, ImageDraw
NAMES = ['MISO', 'CLOH', 'ALYS', 'DUHG', 'NORI', 'ALIX', 'STEL', 'IKEE', 'SHAN', 'ISLA', 'MISH', 'ALBA']
_F = None
def glyphs(root):
    global _F
    if _F is None: _F = json.load(open(os.path.join(root, 'tools', 'pixuf.json')))
    return _F
def text_img(root, s, k, col):
    F = glyphs(root)
    w = sum(len(F.get(c, F[' '])[0]) + 1 for c in s) - 1
    im = Image.new('RGBA', (w * k, 11 * k), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    x = 0
    for c in s:
        g = F.get(c, F[' '])
        for r, row in enumerate(g):
            for i, v in enumerate(row):
                if v == '#': d.rectangle((x + i * k, r * k, x + i * k + k - 1, r * k + k - 1), fill=col)
        x += (len(g[0]) + 1) * k
    return im.crop((0, 2 * k, im.width, 9 * k))   # cap top to below the baseline
def render(root, name, tilt=12):
    W, H = 66, 40
    tag = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(tag)
    d.rounded_rectangle((0, 0, W - 1, H - 1), 5, fill=(214, 24, 30, 255), outline=(90, 0, 8, 255))
    d.rounded_rectangle((3, 13, W - 4, H - 5), 2, fill=(250, 250, 246, 255))
    hi = text_img(root, 'Hi my name is', 1, (255, 255, 255, 255))
    tag.alpha_composite(hi, ((W - hi.width) // 2, 3))
    nm = text_img(root, name, 2, (12, 12, 16, 255))
    tag.alpha_composite(nm, ((W - nm.width) // 2, 13 + (H - 18 - nm.height) // 2))
    S = 4
    big = tag.resize((W * S, H * S), Image.NEAREST)
    pad = Image.new('RGBA', (W * S + 80 * S // 4 * 2, H * S + 80 * S // 4 * 2), (0, 0, 0, 0))
    pad.alpha_composite(big, (40 * S // 4 * 2 // 2, 40 * S // 4 * 2 // 2))
    rot = pad.rotate(tilt, resample=Image.BICUBIC, expand=True)
    sh = Image.new('RGBA', rot.size, (0, 0, 0, 0))
    sh.putalpha(rot.getchannel('A').point(lambda v: v * 150 // 255))   # drop shadow
    out = Image.new('RGBA', (rot.width + 3 * S, rot.height + 3 * S), (0, 0, 0, 0))
    out.alpha_composite(sh, (3 * S, 3 * S)); out.alpha_composite(rot, (0, 0))
    out = out.resize((out.width // S, out.height // S), Image.LANCZOS)
    return out.crop(out.getbbox())
if __name__ == '__main__':
    import sys
    root = sys.argv[1]
    ims = [render(root, n) for n in NAMES]
    sheet = Image.new('RGBA', (sum(i.width for i in ims) + 60, max(i.height for i in ims) + 10), (30, 30, 50, 255))
    x = 5
    for i in ims: sheet.alpha_composite(i, (x, 5)); x += i.width + 5
    sheet.resize((sheet.width * 2, sheet.height * 2), Image.NEAREST).save('/tmp/tags.png')
