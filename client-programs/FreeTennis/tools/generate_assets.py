from pathlib import Path
from PIL import Image, ImageDraw, ImageStat
import math

TOOLS=Path(__file__).resolve().parent
ROOT=TOOLS.parent
DATA=ROOT/'data'; DATA.mkdir(parents=True, exist_ok=True)
SRC=TOOLS/'source_frames'
W,H=240,224
SPRITE_KEY=0xFE  # Mode 3 TRANSLUCENT_COLOR

# Uzebox direct-color format is RRRGGGBB. Never emit 0xFE as a visible
# sprite pixel because Mode 3 treats it as transparent.
def rgb332(r,g,b, sprite=False):
    rv=max(0,min(7,round(r*7/255)))
    gv=max(0,min(7,round(g*7/255)))
    bv=max(0,min(3,round(b*3/255)))
    v=(rv<<5)|(gv<<2)|bv
    if sprite and v==SPRITE_KEY:
        v=0xFF
    return v

def rgb_from_332(v):
    return (((v>>5)&7)*255//7,((v>>2)&7)*255//7,(v&3)*255//3)

# Muted hard-court palette based on Free Tennis's cemento.bmp.png rather than
# the cyan placeholder colors used by pass 12.
C_SURROUND=rgb332(32,76,30)
C_COURT=rgb332(119,152,125)
C_COURT_SHADE=0x6D
C_WHITE=0xFF
C_GRAY=rgb332(160,160,160)
C_DARKGRAY=rgb332(80,80,80)
C_YELLOW=rgb332(245,215,35)

COURT_HALF_W_CM=411.5; COURT_HALF_L_CM=1188.7; SERVICE_Z=594.35

# Projection chosen for a readable 240x224 behind-player view.
def proj_ground(x_cm,z_cm):
    t=max(0.0,min(1.0,(z_cm+COURT_HALF_L_CM)/(2*COURT_HALF_L_CM)))
    s=t**1.20
    y=34.0+(215.0-34.0)*s
    half=42.0+(105.0-42.0)*s
    x=120.0+(x_cm/COURT_HALF_W_CM)*half
    return round(x),round(y)

# ---- Court raster ----
img=Image.new('L',(W,H),C_SURROUND); d=ImageDraw.Draw(img)
left=[]; right=[]
for i in range(257):
    z=-COURT_HALF_L_CM + (2*COURT_HALF_L_CM*i/256)
    left.append(proj_ground(-COURT_HALF_W_CM,z)); right.append(proj_ground(COURT_HALF_W_CM,z))
poly=left+right[::-1]
d.polygon(poly,fill=C_COURT)
# Very sparse shading only; pass 12's 4-pixel cyan striping was too strong.
for y in range(48,216,16):
    xs=[x for x in range(W) if img.getpixel((x,y))==C_COURT]
    if xs:
        d.line((min(xs),y,max(xs),y),fill=C_COURT_SHADE)

def line_world(x1,z1,x2,z2,width=1):
    pts=[]
    for i in range(97):
        a=i/96
        pts.append(proj_ground(x1+(x2-x1)*a,z1+(z2-z1)*a))
    d.line(pts,fill=C_WHITE,width=width)

line_world(-COURT_HALF_W_CM,-COURT_HALF_L_CM,-COURT_HALF_W_CM, COURT_HALF_L_CM,2)
line_world( COURT_HALF_W_CM,-COURT_HALF_L_CM, COURT_HALF_W_CM, COURT_HALF_L_CM,2)
line_world(-COURT_HALF_W_CM,-COURT_HALF_L_CM, COURT_HALF_W_CM,-COURT_HALF_L_CM,2)
line_world(-COURT_HALF_W_CM, COURT_HALF_L_CM, COURT_HALF_W_CM, COURT_HALF_L_CM,2)
for z in (-SERVICE_Z,SERVICE_Z): line_world(-COURT_HALF_W_CM,z,COURT_HALF_W_CM,z,1)
line_world(0,-SERVICE_Z,0,SERVICE_Z,1)
for z,sgn in ((-COURT_HALF_L_CM,1),(COURT_HALF_L_CM,-1)):
    line_world(0,z,0,z+sgn*40,1)
net_l,net_y=proj_ground(-COURT_HALF_W_CM,0); net_r,_=proj_ground(COURT_HALF_W_CM,0)
d.line((net_l-4,net_y+3,net_r+4,net_y+3),fill=C_DARKGRAY,width=1)
d.line((net_l-5,net_y,net_r+5,net_y),fill=C_WHITE,width=1)
for x in range(net_l-5,net_r+6,4): d.line((x,net_y-3,x,net_y),fill=C_GRAY,width=1)
d.rectangle((net_l-6,net_y-7,net_l-4,net_y+5),fill=C_GRAY)
d.rectangle((net_r+4,net_y-7,net_r+6,net_y+5),fill=C_GRAY)

FONT5X7={
'0':["01110","10001","10011","10101","11001","10001","01110"],
'1':["00100","01100","00100","00100","00100","00100","01110"],
'2':["01110","10001","00001","00010","00100","01000","11111"],
'3':["11110","00001","00001","01110","00001","00001","11110"],
'4':["00010","00110","01010","10010","11111","00010","00010"],
'5':["11111","10000","10000","11110","00001","00001","11110"],
'6':["01110","10000","10000","11110","10001","10001","01110"],
'7':["11111","00001","00010","00100","01000","01000","01000"],
'8':["01110","10001","10001","01110","10001","10001","01110"],
'9':["01110","10001","10001","01111","00001","00001","01110"],
'A':["01110","10001","10001","11111","10001","10001","10001"],
'D':["11110","10001","10001","10001","10001","10001","11110"],
'P':["11110","10001","10001","11110","10000","10000","10000"],
'S':["01111","10000","10000","01110","00001","00001","11110"],
'M':["10001","11011","10101","10101","10001","10001","10001"],
'I':["11111","00100","00100","00100","00100","00100","11111"],
}
def stamina_tile():
    arr=[C_SURROUND]*64
    for y in range(3,6):
        for x in range(1,7): arr[y*8+x]=C_YELLOW
    return bytes(arr)

def hud_tile(ch):
    arr=[C_SURROUND]*64
    rows=FONT5X7[ch]
    for y,row in enumerate(rows):
        for x,v in enumerate(row):
            if v=='1': arr[y*8+x+1]=C_WHITE
    return bytes(arr)

def tiles_from_image(im):
    tiles=[]; index={}; mp=[]; pix=im.load()
    for ty in range(H//8):
        for tx in range(W//8):
            t=bytes(pix[tx*8+x,ty*8+y] for y in range(8) for x in range(8))
            if t not in index: index[t]=len(tiles); tiles.append(t)
            mp.append(index[t])
    return tiles,mp

court_tiles,court_map=tiles_from_image(img)
hud_ids={}
for ch in '0123456789ADPSMI':
    hud_ids[ch]=len(court_tiles); court_tiles.append(hud_tile(ch))
stamina_id=len(court_tiles); court_tiles.append(stamina_tile())
with open(DATA/'court.inc','w') as f:
    f.write('#pragma once\n#include <avr/pgmspace.h>\n\n')
    f.write(f'#define COURT_TILE_COUNT {len(court_tiles)}\n')
    for ch,idx in hud_ids.items(): f.write(f'#define HUD_TILE_{ch} {idx}\n')
    f.write(f'#define HUD_TILE_STAMINA {stamina_id}\n')
    f.write('const char court_tiles[] PROGMEM = {\n')
    for i,t in enumerate(court_tiles): f.write('  '+','.join(f'0x{b:02X}' for b in t)+f', /* {i} */\n')
    f.write('};\n\nconst unsigned char court_map[30*28] PROGMEM = {\n')
    for y in range(28): f.write('  '+','.join(str(v) for v in court_map[y*30:(y+1)*30])+',\n')
    f.write('};\n')

# 256-entry perspective LUT matching proj_ground.
y_lut=[]; half_lut=[]; height_lut=[]
for i in range(256):
    t=i/255; s=t**1.20
    y_lut.append(round(34+(215-34)*s)); half_lut.append(round(42+(105-42)*s)); height_lut.append(round(10+6*s))
with open(DATA/'perspective.inc','w') as f:
    f.write('#pragma once\n#include <avr/pgmspace.h>\n')
    for name,arr in [('persp_y',y_lut),('persp_halfw',half_lut),('persp_hscale',height_lut)]:
        f.write(f'const unsigned char {name}[256] PROGMEM = {{\n')
        for i in range(0,256,16): f.write('  '+','.join(map(str,arr[i:i+16]))+',\n')
        f.write('};\n')

# ---- Original Free Tennis sprite conversion ----
# P1 is always the near-side player in this fixed camera and therefore uses
# the original B/back-facing art. P2 is always far-side and uses the original
# A/front-facing art. This avoids storing two unused depth sets per player.
P1_FILES={
'idle':'Battesa/1.png','move0':'Bdestra/1.png','move1':'Bdestra/3.png',
'prep_f':'Bdritto/01.bmp.png','hit_f':'Bdritto/05.bmp.png',
'prep_b':'Brovescio/01.bmp.png','hit_b':'Brovescio/08.bmp.png',
'volley_f':'Bdrittov/4.bmp.png','volley_b':'Brovesciov/4.bmp.png',
'serve_trophy':'Bservizio/08.png','serve_hit':'Bservizio/10.png','smash':'Bsmash/3.bmp.png',
'stretch_f':'Bdrittoforwardstretch/02.png','stretch_b':'Brovescioforwardstretch/2.bmp.png',
'dive_f':'Bdrittoallungo/4.bmp.png','dive_b':'Brovescioallungo/04.bmp.png',
}
P2_FILES={
'idle':'Aattesa/1.bmp.png','move0':'Adestra/1.bmp.png','move1':'Adestra/3.bmp.png',
'prep_f':'Adritto/01.bmp.png','hit_f':'Adritto/06.bmp.png',
'prep_b':'Arovescio/01.bmp.png','hit_b':'Arovescio/07.bmp.png',
'volley_f':'Adrittov/4.bmp.png','volley_b':'Arovesciov/4.bmp.png',
'serve_trophy':'Aservizio/09.png','serve_hit':'Aservizio/16.png','smash':'Asmash/3.bmp.png',
'stretch_f':'Adrittoforwardstretch/2.png','stretch_b':'Arovescioforwardstretch/2.png',
'dive_f':'Adrittoallungo/4.bmp.png','dive_b':'Arovescioallungo/4.bmp.png',
}

def load_source(rel):
    im=Image.open(SRC/rel).convert('RGBA')
    # Several old PNG conversions use a solid chroma-key background rather
    # than alpha. If a corner color occupies much of the image, key it out.
    p=im.load(); corner=p[0,0][:3]
    same=0
    for y in range(im.height):
        for x in range(im.width):
            r,g,b,a=p[x,y]
            if a>240 and abs(r-corner[0])<=3 and abs(g-corner[1])<=3 and abs(b-corner[2])<=3:
                same+=1
    if same > (im.width*im.height)//5:
        for y in range(im.height):
            for x in range(im.width):
                r,g,b,a=p[x,y]
                if abs(r-corner[0])<=8 and abs(g-corner[1])<=8 and abs(b-corner[2])<=8:
                    p[x,y]=(r,g,b,0)
    bbox=im.getchannel('A').getbbox()
    if bbox: im=im.crop(bbox)
    return im

def scaled_source(rel,size,team_rgb):
    src=load_source(rel)
    maxw=size[0]-1
    maxh=size[1]
    scale=min(maxw/src.width,maxh/src.height)
    nw=max(1,round(src.width*scale)); nh=max(1,round(src.height*scale))
    rr=src.resize((nw,nh),Image.Resampling.LANCZOS)
    canvas=Image.new('RGBA',size,(0,0,0,0))
    ox=(size[0]-nw)//2; oy=size[1]-nh
    canvas.alpha_composite(rr,(ox,oy))
    # Tint only probable torso whites in the center of the reduced frame.
    # Skin/racket/shorts retain the original source colors.
    px=canvas.load(); w,h=size
    for y in range(h):
        for x in range(w):
            r,g,b,a=px[x,y]
            if a<72:
                px[x,y]=(0,0,0,0); continue
            if (abs(x-w/2)<=w*0.27 and h*0.15<=y<=h*0.61):
                mx=max(r,g,b); mn=min(r,g,b)
                if mx>150 and (mx-mn)<55:
                    lum=(r+g+b)/(3*255)
                    fac=0.55+0.45*lum
                    r=int(team_rgb[0]*fac); g=int(team_rgb[1]*fac); b=int(team_rgb[2]*fac)
            v=rgb332(r,g,b,True)
            rr2,gg2,bb2=rgb_from_332(v)
            px[x,y]=(rr2,gg2,bb2,255)
    return canvas

def encode_sprite(im):
    out=[]
    for r,g,b,a in im.getdata():
        if a<72: out.append(SPRITE_KEY)
        else: out.append(rgb332(r,g,b,True))
    return bytes(out)

transparent_tile=bytes([SPRITE_KEY]*64)
sprite_tiles=[transparent_tile]
sprite_index={transparent_tile:0}

def append_tiled(im):
    ids=[]; w,h=im.size
    for ty in range((h+7)//8):
        for tx in range((w+7)//8):
            tile=Image.new('RGBA',(8,8),(0,0,0,0))
            crop=im.crop((tx*8,ty*8,min(tx*8+8,w),min(ty*8+8,h)))
            tile.alpha_composite(crop,(0,0))
            arr=encode_sprite(tile)
            idx=sprite_index.get(arr)
            if idx is None:
                idx=len(sprite_tiles); sprite_index[arr]=idx; sprite_tiles.append(arr)
            ids.append(idx)
    return ids

# Near P1: 16x24 standing, 24x16 dive. Far P2 is enlarged from pass 12's
# 8x16 to 16x16, still using the existing sprite record budget.
p1={}
for key,rel in P1_FILES.items():
    size=(24,16) if key.startswith('dive') else (16,24)
    p1[key]=append_tiled(scaled_source(rel,size,(45,105,220)))
p2={}
for key,rel in P2_FILES.items():
    size=(16,16)
    p2[key]=append_tiled(scaled_source(rel,size,(220,65,55)))

# Ball / shadow use the correct 0xFE transparent key as well.
ball=Image.new('RGBA',(8,8),(0,0,0,0)); bd=ImageDraw.Draw(ball)
ball_rgb=rgb_from_332(C_YELLOW)
bd.ellipse((1,1,6,6),fill=(*ball_rgb,255)); bd.point((3,2),fill=(255,255,255,255))
ballid=append_tiled(ball)[0]
shadow=Image.new('RGBA',(8,8),(0,0,0,0)); sd=ImageDraw.Draw(shadow)
shadow_rgb=rgb_from_332(C_DARKGRAY)
sd.ellipse((1,4,6,6),fill=(*shadow_rgb,255)); shadowid=append_tiled(shadow)[0]

if len(sprite_tiles)>255:
    raise SystemExit(f'too many sprite tiles for byte maps: {len(sprite_tiles)}')

def emit_map(f,name,w,h,ids):
    assert len(ids)==w*h,(name,len(ids),w*h)
    f.write(f'const char {name}[] PROGMEM = {{{w},{h},'+','.join(map(str,ids))+'};\n')

with open(DATA/'sprites.inc','w') as f:
    f.write('#pragma once\n#include <avr/pgmspace.h>\n\n')
    f.write(f'#define TENNIS_SPRITE_TILE_COUNT {len(sprite_tiles)}\n')
    f.write(f'#define TENNIS_SPRITE_KEY 0x{SPRITE_KEY:02X}\n')
    f.write('const char tennis_sprite_tiles[] PROGMEM = {\n')
    for i,t in enumerate(sprite_tiles): f.write('  '+','.join(f'0x{b:02X}' for b in t)+f', /* {i} */\n')
    f.write('};\n\n')
    for key in ['idle','move0','move1','prep_f','prep_b','hit_f','hit_b','volley_f','volley_b','serve_trophy','serve_hit','smash','stretch_f','stretch_b']:
        suffix={'prep_f':'prep_fore','prep_b':'prep_back','hit_f':'hit_fore','hit_b':'hit_back',
                'volley_f':'volley_fore','volley_b':'volley_back','stretch_f':'stretch_fore','stretch_b':'stretch_back'}.get(key,key)
        emit_map(f,f'map_player1_near_{suffix}',2,3,p1[key])
        emit_map(f,f'map_player2_far_{suffix}',2,2,p2[key])
    emit_map(f,'map_player1_near_dive_fore',3,2,p1['dive_f'])
    emit_map(f,'map_player1_near_dive_back',3,2,p1['dive_b'])
    emit_map(f,'map_player2_far_dive_fore',2,2,p2['dive_f'])
    emit_map(f,'map_player2_far_dive_back',2,2,p2['dive_b'])
    emit_map(f,'map_ball',1,1,[ballid]); emit_map(f,'map_shadow',1,1,[shadowid])

# ---- Previews in actual decoded RGB332 colors ----
def court_preview():
    rgb=Image.new('RGB',(W,H))
    for y in range(H):
        for x in range(W): rgb.putpixel((x,y),rgb_from_332(img.getpixel((x,y))))
    rgb.resize((W*3,H*3),Image.Resampling.NEAREST).save(ROOT/'pass13_court_preview.png')

def anim_preview():
    order=[('IDLE','idle'),('STEP A','move0'),('STEP B','move1'),('FORE PREP','prep_f'),('FORE HIT','hit_f'),
           ('BACK HIT','hit_b'),('VOLLEY','volley_f'),('SERVE SET','serve_trophy'),('SERVE HIT','serve_hit'),('SMASH','smash'),
           ('STRETCH','stretch_f'),('DIVE','dive_f')]
    cellw,cellh=100,175; cols=6; rows=2
    sheet=Image.new('RGB',(cellw*cols,cellh*rows),(46,78,42))
    for i,(label,key) in enumerate(order):
        srcimg=scaled_source(P1_FILES[key],(24,16) if key=='dive_f' else (16,24),(45,105,220))
        sc=6
        big=srcimg.resize((srcimg.width*sc,srcimg.height*sc),Image.Resampling.NEAREST)
        cell=Image.new('RGB',(cellw,cellh),(46,78,42))
        cell.paste(big.convert('RGB'),((cellw-big.width)//2,8),big.getchannel('A'))
        ImageDraw.Draw(cell).text((4,154),label,fill='white')
        sheet.paste(cell,((i%cols)*cellw,(i//cols)*cellh))
    sheet.save(ROOT/'pass13_animation_preview.png')

court_preview(); anim_preview()

# Sanity checks for the actual Mode 3 key and byte maps.
assert sprite_tiles[0]==bytes([SPRITE_KEY]*64)
assert any(SPRITE_KEY in t for t in sprite_tiles[1:])
print('court tiles',len(court_tiles),'sprite tiles',len(sprite_tiles),'sprite key',hex(SPRITE_KEY),'net y',net_y)
