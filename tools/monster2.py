import math, random
from PIL import Image, ImageDraw, ImageFilter
G_DARK=(22,58,16,255); G_MID=(52,112,30,255); G_LIGHT=(98,160,44,255); G_HI=(176,214,70,255)
BAYER=[[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
def fuzz_blob(img,cx,cy,rx,ry,rnd,strands=1.0):
    """a fur clump: clean banded shading (light from the top left), ordered dither between bands, tufts round the edge"""
    pxs=img.load(); W,H=img.size
    for y in range(int(cy-ry)-1,int(cy+ry)+2):
        for x in range(int(cx-rx)-1,int(cx+rx)+2):
            if not(0<=x<W and 0<=y<H): continue
            dx=(x-cx)/rx; dy=(y-cy)/ry
            r2=dx*dx+dy*dy
            if r2>1: continue
            lit=-dx*0.45-dy*0.85+(1-r2)*0.35
            v=lit*2.2+1.6+(BAYER[y&3][x&3]/16-0.5)*0.9
            c=G_HI if v>3.0 else G_LIGHT if v>1.9 else G_MID if v>0.7 else G_DARK
            pxs[x,y]=c
    d=ImageDraw.Draw(img)
    n=int(2*math.pi*max(rx,ry)*0.35*strands)
    for i in range(n):
        a=rnd.uniform(0,2*math.pi)
        x=cx+math.cos(a)*rx*0.92; y=cy+math.sin(a)*ry*0.92
        up=-math.sin(a)
        c=G_HI if up>0.5 else G_LIGHT if up>-0.2 else G_MID
        l=rnd.uniform(2,4); ang=a+rnd.uniform(-.35,.35)
        for o in (-1,0,1):
            ox,oy=-math.sin(ang)*o,math.cos(ang)*o
            d.line([x+ox,y+oy,x+ox+math.cos(ang)*l*(1-abs(o)*0.4),y+oy+math.sin(ang)*l*(1-abs(o)*0.4)],fill=c)

def monster(img,cx,cy,mouth=1.0,clawphase=0.0,scale=1.0,seed=4,look=0.0,blink=0.0):
    S=scale; rnd=random.Random(seed+1000)
    d=ImageDraw.Draw(img)
    # arms with claws, waving up from the sides
    for side in (-1,1):
        ph=clawphase+(0.9 if side>0 else 0)
        pts=[(cx+side*52*S,cy+22*S),(cx+side*88*S,cy+34*S),(cx+side*106*S,cy+12*S),(cx+side*(98+8*math.sin(ph))*S,cy+(-30+8*math.cos(ph))*S)]
        for i in range(len(pts)-1):
            (x0,y0),(x1,y1)=pts[i],pts[i+1]
            steps=int(math.hypot(x1-x0,y1-y0)/3)+1
            for s in range(steps+1):
                t=s/steps
                fuzz_blob(img,x0+(x1-x0)*t,y0+(y1-y0)*t,11*S,11*S,rnd,strands=0.25)
        ex,ey=pts[-1]
        d=ImageDraw.Draw(img)
        for t in (-1,0,1):
            a=-math.pi/2+side*0.25+t*0.5
            base=(ex+math.cos(a)*8*S,ey+math.sin(a)*8*S)
            tip=(ex+math.cos(a+side*0.25)*22*S,ey+math.sin(a+side*0.25)*22*S)
            n=(math.cos(a+1.57)*3*S,math.sin(a+1.57)*3*S)
            d.polygon([(base[0]+n[0],base[1]+n[1]),(base[0]-n[0],base[1]-n[1]),tip],fill=(236,230,205,255),outline=(120,100,70,255))
    rnd=random.Random(seed)
    # antennae (curled knobs)
    d=ImageDraw.Draw(img)
    for side in (-1,1):
        x0,y0=cx+side*38*S,cy-52*S
        pts=[]
        for i in range(14):
            t=i/13
            x=x0+side*(30*t)*S; y=y0-(26*math.sin(t*2.4))*S
            pts.append((x,y))
        for (x,y) in pts:
            fuzz_blob(img,x,y,5*S,5*S,rnd,strands=0.3)
        x,y=pts[-1]
        fuzz_blob(img,x,y+3*S,7*S,7*S,rnd,strands=0.6)
    # head
    hw,hh=78*S,64*S
    if mouth>1.0: # the jaw drops: the head stretches down with it
        fuzz_blob(img,cx,cy+(mouth-1)*30*S,hw*0.9,hh,random.Random(seed+7),strands=1.0)
    fuzz_blob(img,cx,cy,hw,hh,rnd,strands=1.2)
    d=ImageDraw.Draw(img)
    # mouth: wide grin
    mw=60*S; mt=cy+2*S; mb=cy+(2+44*mouth)*S
    poly=[]
    for i in range(41):
        t=i/40*2-1
        poly.append((cx+t*mw, mt-6*S*(1-t*t)+4*S*t*t))      # upper lip, gentle frown-arch
    for i in range(40,-1,-1):
        t=i/40*2-1
        poly.append((cx+t*mw*0.98, mt+4*S*t*t+(mb-mt)*math.sqrt(max(0,1-t**4))))
    d.polygon(poly,fill=(6,4,4,255))
    if mouth>1.15: # an open throat: dark red, deeper in the middle
        my=(mt+mb)/2+4*S
        for k,c in ((1.0,(60,6,14,255)),(0.7,(34,2,8,255)),(0.4,(12,0,2,255))):
            d.ellipse([cx-mw*0.6*k,my-(mb-mt)*0.32*k,cx+mw*0.6*k,my+(mb-mt)*0.32*k],fill=c)
    # a tongue lying in the bottom of the mouth
    T=Image.new('RGBA',img.size,(0,0,0,0)); td=ImageDraw.Draw(T)
    ty=mb-(9+13*max(0,min(1,(mouth-1)/0.75)))*S
    td.ellipse([cx-30*S,ty-9*S,cx+30*S,ty+14*S],fill=(176,40,72,255))
    td.ellipse([cx-24*S,ty-7*S,cx+20*S,ty+2*S],fill=(214,84,110,255))
    td.ellipse([cx-14*S,ty-6*S,cx+4*S,ty-2*S],fill=(240,140,160,255))
    td.line([cx,ty-6*S,cx,ty+8*S],fill=(120,20,48,255),width=max(1,int(S)))
    Mk=Image.new('L',img.size,0); ImageDraw.Draw(Mk).polygon(poly,fill=255)
    img.paste(T,(0,0),Image.composite(T.getchannel('A'),Image.new('L',img.size,0),Mk))
    d=ImageDraw.Draw(img)
    # gum band along the top
    gum=[(x,y) for x,y in poly[:41]]+[(x,y+5*S) for x,y in reversed(poly[:41])]
    d.polygon(gum,fill=(150,32,62,255))
    d.line(poly[:41],fill=(90,12,32,255),width=max(1,int(S)))
    # teeth
    n=11
    for i in range(n):
        t=(i+0.5)/n*2-1
        x=cx+t*mw*0.95
        ytop=mt-6*S*(1-t*t)+4*S*t*t+5*S
        ybot=mt+4*S*t*t+(mb-mt)*math.sqrt(max(0,1-t**4))
        L=min((ybot-ytop)*0.62,28*S); w=mw/n*0.95
        d.polygon([(x-w,ytop),(x+w,ytop),(x+w*0.1,ytop+L)],fill=(244,240,226,255))
        d.line([(x+w,ytop),(x+w*0.1,ytop+L)],fill=(170,165,150,255))
        if i<n-1:
            t2=(i+1)/n*2-1; x2=cx+t2*mw*0.95
            yb2=mt+4*S*t2*t2+(mb-mt)*math.sqrt(max(0,1-t2**4))
            Lb=min((yb2-ytop)*0.6,27*S)
            d.polygon([(x2-w,yb2+1),(x2+w,yb2+1),(x2-w*0.1,yb2-Lb)],fill=(236,232,215,255))
            d.line([(x2-w,yb2+1),(x2-w*0.1,yb2-Lb)],fill=(170,165,150,255))
    # a string of drool from an upper tooth
    for t,frac in ((-0.42,0.75),(0.5,0.55)):
        x=cx+t*mw*0.95; y0=mt-6*S*(1-t*t)+4*S*t*t+14*S; y1=y0+(mb-mt)*frac*0.6
        d.line([x,y0,x+1*S,y1],fill=(200,240,210,255),width=max(1,int(S*1.2)))
        d.ellipse([x-2*S,y1-1*S,x+2.6*S,y1+3.6*S],fill=(210,250,220,255))
        d.point((x,y1),fill=(255,255,255,255))
    # and a drip over the bottom lip, down the chin
    t=0.55; x=cx+t*mw*0.98; y0=mt+4*S*t*t+(mb-mt)*math.sqrt(max(0,1-t**4))-2*S; y1=y0+13*S
    d.line([x,y0,x,y1],fill=(190,235,200,255),width=max(1,int(S*1.6)))
    d.ellipse([x-2.4*S,y1-1*S,x+2.4*S,y1+4*S],fill=(205,248,215,255)); d.point((x-1,y1),fill=(255,255,255,255))
    # yellow fuzz fringe round the mouth
    for _ in range(int(140*S)):
        i=rnd.randrange(len(poly)); x,y=poly[i]
        out=-1 if i<41 else 1
        l=rnd.uniform(2,5)*S; a=math.pi/2*out+rnd.uniform(-.8,.8)
        d.line([x,y+out*1,x+math.cos(a)*l,y+math.sin(a)*l],fill=rnd.choice([G_HI,(214,226,96,255),G_LIGHT]))
    # big eyes with glowing red irises
    E=[(cx-side*0,0) for side in ()]
    def eyepos(side): return cx+side*27*S, cy-30*S
    er=22*S
    def glowfn(dd):
        for side in (-1,1):
            ex,ey=eyepos(side); dd.ellipse([ex-er*0.7,ey-er*0.7+3*S,ex+er*0.7,ey+er*0.7+3*S],fill=(255,0,0,255))
    L=Image.new('RGBA',img.size,(0,0,0,0)); glowfn(ImageDraw.Draw(L))
    b=L.filter(ImageFilter.GaussianBlur(7*S)); a=b.getchannel('A').point(lambda v:min(255,int(v*2.6))); b.putalpha(a)
    img.alpha_composite(b)
    d=ImageDraw.Draw(img)
    for side in (-1,1):
        ex,ey=eyepos(side)
        d.ellipse([ex-er-2,ey-er-2,ex+er+2,ey+er+2],fill=(120,90,50,255))
        d.ellipse([ex-er,ey-er,ex+er,ey+er],fill=(238,232,214,255))
        d.chord([ex-er,ey-er,ex+er,ey+er],50,130,fill=(214,206,184,255))
        ir=er*0.55; ix,iy=ex+side*1*S+look*er*0.5,ey+3*S
        d.ellipse([ix-ir,iy-ir,ix+ir,iy+ir],fill=(200,0,0,255))
        d.ellipse([ix-ir*0.75,iy-ir*0.75,ix+ir*0.75,iy+ir*0.75],fill=(255,60,30,255))
        pr=ir*0.42
        d.ellipse([ix-pr,iy-pr,ix+pr,iy+pr],fill=(15,0,0,255))
        d.rectangle([ix-ir*0.5,iy-ir*0.55,ix-ir*0.5+max(1,S),iy-ir*0.55+max(1,S)],fill=(255,240,220,255))
    L2=Image.new('RGBA',img.size,(0,0,0,0)); d2=ImageDraw.Draw(L2)
    for side in (-1,1):
        ex,ey=eyepos(side); ir=er*0.6; ix,iy=ex+side*1*S+look*er*0.5,ey+3*S
        d2.ellipse([ix-ir,iy-ir,ix+ir,iy+ir],fill=(255,30,10,255))
    b2=L2.filter(ImageFilter.GaussianBlur(3.5*S)); b2.putalpha(b2.getchannel('A').point(lambda v:min(200,int(v*1.4))))
    if blink<0.99: img.alpha_composite(b2)
    d=ImageDraw.Draw(img)
    for side in (-1,1):
        ex,ey=eyepos(side); ir=er*0.55; ix,iy=ex+side*1*S+look*er*0.5,ey+3*S
        pr=ir*0.42; d.ellipse([ix-pr,iy-pr,ix+pr,iy+pr],fill=(15,0,0,255))
        d.rectangle([ix-ir*0.5,iy-ir*0.55,ix-ir*0.5+max(1,S),iy-ir*0.55+max(1,S)],fill=(255,240,220,255))
    if blink>0: # eyelids of fur closing from the top
        for side in (-1,1):
            ex,ey=eyepos(side); R=er+2.5; yb=ey-R+2*R*blink
            Mk=Image.new('L',img.size,0); md=ImageDraw.Draw(Mk)
            md.ellipse([ex-R,ey-R,ex+R,ey+R],fill=255); md.rectangle([0,yb,img.size[0],img.size[1]],fill=0)
            lid=Image.new('RGBA',img.size,(0,0,0,0)); fuzz_blob(lid,ex,ey,R,R,random.Random(77+side),strands=0)
            img.paste(lid,(0,0),Mk)
            w=math.sqrt(max(0,R*R-(yb-ey)**2))
            d=ImageDraw.Draw(img); d.line([ex-w,yb,ex+w,yb],fill=G_DARK,width=max(1,int(S*1.4)))
    # heavy brows of fur over eyes
    for side in (-1,1):
        ex,ey=eyepos(side)
        for _ in range(int(30*S)):
            x=ex+rnd.uniform(-er,er); y=ey-er+rnd.uniform(-2,3)*S
            d.line([x,y,x+rnd.uniform(-2,2),y-rnd.uniform(1,4)*S],fill=rnd.choice([G_LIGHT,G_HI,G_MID]))

def polish(layer,rim=(120,205,150)):
    """a dark outline round the whole creature and a soft rim light along its top edge.
    Stray fur pixels (almost no solid neighbours) are dropped first, so the outline and the
    rim run clean instead of leaving pale specks round the fur."""
    a=layer.getchannel('A').point(lambda v:255 if v>100 else 0)
    p=layer.load(); m=a.load(); W,H=layer.size
    def solid(x,y): return 0<=x<W and 0<=y<H and m[x,y]
    for _ in range(2):
        drop=[(x,y) for y in range(H) for x in range(W) if m[x,y] and
              sum(solid(x+dx,y+dy) for dx in (-1,0,1) for dy in (-1,0,1) if dx or dy)<3]
        for x,y in drop: m[x,y]=0
    out=layer.copy(); o=out.load()
    for y in range(H):
        for x in range(W):
            if m[x,y]:
                if not solid(x,y-1) and solid(x-1,y) and solid(x+1,y):
                    r,g,b,_=p[x,y]; o[x,y]=(int(r*0.55+rim[0]*0.45),int(g*0.55+rim[1]*0.45),int(b*0.55+rim[2]*0.45),255)
                else: o[x,y]=p[x,y][:3]+(255,)
            else:
                o[x,y]=(0,0,0,0)
                for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
                    if solid(x+dx,y+dy): o[x,y]=(8,22,8,255); break
    return out
