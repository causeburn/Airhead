"""Builds src/assets.h from the art: heroes (cut from the sheet), Pixuf glyphs, the monster's frames
(game and title screen) and the title lettering. Run: python3 -I tools/gen_assets.py <repo>"""
import sys, json, math, random, os
root=sys.argv[1]
sys.path.insert(0,os.path.join(root,'tools'))
from PIL import Image, ImageDraw
from monster2 import monster, polish
from title2 import render as title_render
from gameover import render as gameover_render, M as OVER_M
from nametag import render as tag_render, NAMES
CW,CH=188,160
out=[]
def arr(name,img,keep_alpha=True):
    img=img.convert('RGBA'); w,h=img.size; px=list(img.get_flattened_data()) if hasattr(img,'get_flattened_data') else list(img.getdata())
    vals=[]
    for r,g,b,a in px:
        if not keep_alpha: a=255
        vals.append(f"0x{a:02x}{r:02x}{g:02x}{b:02x}u")
    out.append(f"static const unsigned {name}[{w*h}]={{")
    for i in range(0,len(vals),12): out.append(','.join(vals[i:i+12])+',')
    out.append("};")
    return w,h
# heroes
out.append("#define HEROES 12")
dims=[]
for i in range(12):
    w,h=arr(f"hero{i}",Image.open(os.path.join(root,'assets','v2',f'spr{i}.png')))
    dims.append((w,h))
out.append("static const unsigned *const hero_px[HEROES]={"+','.join(f"hero{i}" for i in range(12))+"};")
out.append("static const unsigned char hero_wh[HEROES][2]={"+','.join(f"{{{w},{h}}}" for w,h in dims)+"};")
# font: rows -2..8 relative to cap top (row 2 = cap top, row 7 = baseline)
F=json.load(open(os.path.join(root,'tools','pixuf.json')))
out.append("/* Pixuf by erytau (CC BY 4.0), traced from its specimen: width, then 11 rows of bits (bit 0 = left) */")
out.append("static const unsigned short font[95][12]={")
for c in range(32,127):
    ch=chr(c); bm=F.get(ch)
    if bm is None: bm=F.get(ch.upper(),F[' '])
    w=len(bm[0]); rows=[sum(1<<i for i,v in enumerate(r) if v=='#') for r in bm]
    out.append("{"+str(w)+","+",".join(map(str,rows))+"},")
out.append("};")
# monster: game background frames (mouth at the screen's centre, 94,80)
NF=6
out.append(f"#define MON_FRAMES {NF}")
for f in range(NF):
    img=Image.new('RGBA',(CW,CH),(0,0,0,255)); Ly=Image.new('RGBA',(CW,CH),(0,0,0,0))
    monster(Ly,94,63,mouth=1.0,clawphase=f*2*math.pi/NF,scale=0.72); img.alpha_composite(polish(Ly))
    arr(f"mon{f}",img,False)
# the eyes, drawn over the game's monster at run time: five places to look, then half and fully shut
EX0,EY0,EX1,EY1=48,14,141,61
EYES=[(-1,0),(-0.5,0),(0,0),(0.5,0),(1,0),(0,0.55),(0,1)]
out.append(f"#define EYE_X {EX0}\n#define EYE_Y {EY0}\n#define EYE_W {EX1-EX0}\n#define EYE_H {EY1-EY0}\n#define EYE_FRAMES {len(EYES)}")
for i,(lk,bl) in enumerate(EYES):
    img=Image.new('RGBA',(CW,CH),(0,0,0,255)); Ly=Image.new('RGBA',(CW,CH),(0,0,0,0))
    monster(Ly,94,63,mouth=1.0,clawphase=0,scale=0.72,look=lk,blink=bl); img.alpha_composite(polish(Ly))
    arr(f"eye{i}",img.crop((EX0,EY0,EX1,EY1)),False)
out.append("static const unsigned *const eye_px[EYE_FRAMES]={"+','.join(f"eye{i}" for i in range(len(EYES)))+"};")
out.append("static const unsigned *const mon_px[MON_FRAMES]={"+','.join(f"mon{f}" for f in range(NF))+"};")
# the monster eating: its mouth opens wide as the hero falls, then shuts
EAT=[1.25,1.5,1.75,2.0,1.4,0.8,0.4,0.15]
out.append(f"#define EAT_FRAMES {len(EAT)}")
for f,m in enumerate(EAT):
    img=Image.new('RGBA',(CW,CH),(0,0,0,255)); Ly=Image.new('RGBA',(CW,CH),(0,0,0,0))
    monster(Ly,94,63,mouth=m,clawphase=f*0.9,scale=0.72); img.alpha_composite(polish(Ly))
    arr(f"eat{f}",img,False)
out.append("static const unsigned *const eat_px[EAT_FRAMES]={"+','.join(f"eat{f}" for f in range(len(EAT)))+"};")
S=0.72
out.append(f"#define EAT_MOUTH_Y {int(63+(2+(2+44*2.0))/2*S+4*S)} /* the open throat's middle */")
# title screen background: stars, the monster peeking up from the bottom
NI=4
out.append(f"#define INTRO_FRAMES {NI}")
for f in range(NI):
    img=Image.new('RGBA',(CW,CH),(0,0,0,255)); d=ImageDraw.Draw(img)
    rnd=random.Random(5)
    for _ in range(45):
        x,y=rnd.randint(0,CW-1),rnd.randint(0,110); c=rnd.randint(50,160); d.point((x,y),fill=(c,c,min(255,c+40),255))
    Ly=Image.new('RGBA',(CW,CH),(0,0,0,0)); monster(Ly,CW//2,165,mouth=0.9,clawphase=f*2*math.pi/NI,scale=0.7); img.alpha_composite(polish(Ly))
    arr(f"intro{f}",img,False)
out.append("static const unsigned *const intro_px[INTRO_FRAMES]={"+','.join(f"intro{f}" for f in range(NI))+"};")
T=title_render('AIRHEAD!',h=24)
w,h=arr("title_px",T)
out.append(f"#define TITLE_W {w}\n#define TITLE_H {h}")
tw=[]
for i,nm in enumerate(NAMES):
    tw.append(arr(f"tag{i}",tag_render(root,nm)))
out.append("static const unsigned *const tag_px[HEROES]={"+','.join(f"tag{i}" for i in range(12))+"};")
out.append("static const unsigned char tag_wh[HEROES][2]={"+','.join(f"{{{w},{h}}}" for w,h in tw)+"};")
w,h=arr("over_px",gameover_render())
out.append(f"#define OVER_W {w}\n#define OVER_H {h}\n#define OVER_M {OVER_M}")
open(os.path.join(root,'src','assets.h'),'w').write("/* generated by tools/gen_assets.py */\n"+"\n".join(out)+"\n")
# icons for the Q2's menus
def icon(size,path,scale):
    img=Image.new('RGBA',(size,size),(0,0,0,255))
    s=Image.open(os.path.join(root,'assets','v2','spr0.png')); s=s.resize((s.width*scale,s.height*scale),Image.NEAREST)
    img.alpha_composite(s,((size-s.width)//2,(size-s.height)//2))
    img.convert('RGB').save(path)
os.makedirs(os.path.join(root,'build'),exist_ok=True)
icon(52,os.path.join(root,'build','icon.png'),3)
icon(40,os.path.join(root,'build','icon-40.png'),2)
# pane: Home's square, the monster's face
p=Image.new('RGBA',(CW,CH),(0,0,0,255)); monster(p,94,63,scale=0.72)
p=p.crop((94-55,63-55,94+55,63+55)).resize((96,96),Image.NEAREST); p.convert('RGB').save(os.path.join(root,'build','pane.png'))
print('assets ok', os.path.getsize(os.path.join(root,'src','assets.h')))
