"""Pictures for the Base 1 program, taken from the ROM: room pictures for SPI RAM,
sprites, wall pictures and the electric fence for flash. Nearest sampling, 4bpp."""
import json
from pathlib import Path
import numpy as np
from PIL import Image
from stage_assets import Rom
from jungle_assets import tile,pack,ROOT,OUT
D=OUT/'base'
CYC=64                                  # the palette entry that changes every eight fields
COMMON=[0x20,0x26,0x16,0x37,0x12,0x36,0x00,0x06]
ROOM=[CYC,0x10,0x09,0x0c,0x1b];BOSS=[CYC,0x08,0x22,0x02]
CYCLE={'room':(0x02,0x22,0x32,0x22),'boss':(0x06,0x16,0x26,0x16)}
BOSS_CODES=set(range(0xd,0x10))|{0x24,0x25,0x91}|set(range(0x5d,0x65))
PLAYER=[2,3,4,5,6,8,9,0xd,0xe,0xf,*range(0x50,0x59),0x91]
CODES=PLAYER+[0x93,0x96,0x97,0x98]+[0x1e,0x1f,0x20,0x21,0x22,0x23,0x24,0x25,0x2f,0x30,0x31,0x32,0x33,0x34,*range(0x35,0x3b),0x47,*range(0x5d,0x65),0x82,0x83,0x94,0x95,*range(0x99,0xaa)]
TWO=set(PLAYER)|{0x93,0x96,0x97,0x98,0x1e}   # also needed in palette 1
FORCE={**{c:1 for c in range(0x2f,0x35)},**{c:2 for c in range(0x35,0x3b)},0x9d:2,0x9e:2,0x9f:2}
rom=Rom()
def rgb():return [tuple(v) for v in np.frombuffer(Path('/usr/share/fceux/palettes/FCEUX.pal').read_bytes()[:192],dtype=np.uint8).reshape(64,3).tolist()]
RGB=rgb()
def indexes(extra):
    m={0x0f:1}
    for n,c in enumerate(COMMON+extra):m[c]=2+n
    m[0x30]=m[0x20];return m
MAP={'room':indexes(ROOM),'boss':indexes(BOSS)}
def dac(c):r,g,b=RGB[c];return round(r*7/255)|round(g*7/255)<<3|round(b*3/255)<<6
def colours(kind):
    v=[0]*16
    for c,i in MAP[kind].items():v[i]=dac(CYCLE[kind][0] if c==CYC else c)
    v[0]=0x07;return v
H=rom.get(2,0xb319+32,32)
PPU={'room':rom.ppu(1),'boss':rom.ppu(8)}
BG={'room':rom.palette((9,0xa,4,0x24)),'boss':rom.palette((0x11,0x12,0x13,0x16))}
SPR={'room':rom.palette((0,1,0x22,0x2a)),'boss':rom.palette((0,1,0x22,0x21))}
def bgmap(kind):
    t=[MAP[kind][int(c)] if k not in(15,) else MAP[kind][CYC] for k,c in enumerate(BG[kind])]
    for k in range(0,16,4):t[k]=1
    return np.array(t,dtype=np.uint8)
def cell(tiles,attr,kind,w=4):
    out=np.zeros((len(tiles)//w*8,w*8),dtype=np.uint8);m=bgmap(kind)
    for j,t in enumerate(tiles):
        x,y=j%w,j//w;p=attr if w==2 else attr>>((y//2)*4+(x//2)*2)&3
        out[y*8:y*8+8,x*8:x*8+8]=m[p*4+tile(PPU[kind],t)]
    return out[::2,::2]
def lab(bank,name):
    import recompile as R
    p=lab.__dict__.setdefault('p',R.Program());i=p.labels[name];out=[]
    while len(out)<2048 and i is not None and i.kind=='data' and i.op=='.byte':
        out+=[p.resolve(a,i.bank)[1]&255 for a in i.arg];i=i.nxt
    return out
def screen(cells,kind,tp,ap):
    im=np.zeros((112,128),dtype=np.uint8)
    for n,m in enumerate(cells):
        im[n//8*16:n//8*16+16,n%8*16:n%8*16+16]=cell(rom.get(3,tp+m*16,16),rom.get(3,ap+m)[0],kind)
    return im
def backgrounds():
    mp,tp,ap=(int.from_bytes(H[k:k+2],'little') for k in(2,4,6));out={}
    for n in (0,12,16,1,2,3):
        out[n]=screen(rom.cells(rom.word(2,mp+n*2),56),'room',tp,ap)
    out['boss']=screen(rom.cells(rom.word(2,0x9013),56),'boss',0xb57a,0xbd7a)
    return out
def room_attr(y,x):
    """palette of a 16x16 block of the first room"""
    mp,ap=int.from_bytes(H[2:4],'little'),int.from_bytes(H[6:8],'little')
    m=rom.cells(rom.word(2,mp),56)[y//32*8+x//32];a=rom.get(3,ap+m)[0]
    return a>>((y//16&1)*4+(x//16&1)*2)&3
def patches():
    big=[];a=lab(3,'level_2_nametable_update_supertile_data');p=lab(3,'level_2_nametable_update_palette_data')
    for k in range(4):big.append(cell(a[k*16:k*16+16],p[k],'room'))
    a=lab(3,'level_2_4_nametable_update_supertile_data');p=lab(3,'level_2_4_boss_nametable_update_palette_data')
    for k in range(6):big.append(cell(a[k*16:k*16+16],p[k],'boss'))
    a=lab(3,'level_2_4_tile_animation');assert all(v==0 for v in a[:55:5])
    attr={room_attr(y,x) for y,x in((64,120),(72,120),(88,96),(88,120),(88,144),(96,120))};assert len(attr)==1,attr
    small=[cell(a[k*5+1:k*5+5],attr.copy().pop(),'room',2) for k in range(11)]
    return big,small
def fence():
    """pictures of the four fence tiles in the four flicker steps and switched off"""
    back=lab(7,'pattern_tile_bg_00')[:64];over=lab(7,'pattern_tile_fence_tbl')[:40];out=[]
    attr={room_attr(y,x) for y in(128,144) for x in(64,96,160)}
    m=bgmap('room')
    for step in range(5):
        for t in range(4):
            data=bytes(back[t*16+k]|over[step*8+(k&7)] for k in range(16))
            a=np.array([[(data[y]>>(7-x)&1)|(data[y+8]>>(7-x)&1)<<1 for x in range(8)] for y in range(8)])
            out.append(m[FENCE*4+a][::2,::2])
    return out
def sprite(code,kind,pal):
    ppu=PPU[kind];ptr=rom.word(1,0xb030+(code-1)*2);n=rom.get(1,ptr)[0];ptr+=1;parts=[]
    if n==254:
        t,a=rom.get(1,ptr,2);parts=[(-4,-8,t,a)]
    else:
        for _ in range(n):
            if rom.get(1,ptr)[0]==128:ptr=rom.word(1,ptr+1)
            dy,t,a,dx=rom.get(1,ptr,4);ptr+=4;parts.append(((dx^128)-128,(dy^128)-128,t,a))
    c=np.zeros((96,96),np.uint8)
    for dx,dy,t,a in reversed(parts):
        px=np.concatenate((tile(ppu,t&254,(t&1)*4096),tile(ppu,(t&254)+1,(t&1)*4096)))
        if a&64:px=px[:,::-1]
        if a&128:px=px[::-1]
        q=a&3 if pal is None else pal
        colour=np.array([0]+[MAP[kind][int(v)] for v in SPR[kind][q*4+1:q*4+4]],np.uint8)[px]
        r=c[48+dy:64+dy,48+dx:56+dx];r[px!=0]=colour[px!=0]
    ys,xs=np.where(c!=0)
    l,t=int(xs.min())//4*4,int(ys.min())//2*2;r,b=(int(xs.max())+4)//4*4,(int(ys.max())+2)//2*2
    return c[t:b,l:r][::2,::2],(l-48)//4,(t-48)//2
def medals():
    """the life medal and GAME OVER, for player 1 (palette 0) and player 2 (palette 1)"""
    out=[]
    for q in(0,1):
        col=np.array([0]+[MAP['room'][int(v)] for v in SPR['room'][q*4+1:q*4+4]],np.uint8)
        for t in(0x0a,2,4,6,8):
            px=np.concatenate((tile(PPU['room'],t,0),tile(PPU['room'],t+1,0)))
            out.append(col[px][1::2,::2])
    return out
def export():
    D.mkdir(parents=True,exist_ok=True)
    global FENCE
    FENCE=room_attr(136,96);assert FENCE==room_attr(152,96)==room_attr(136,64)
    bg=backgrounds();ram=bytearray(b'\xff'*0x17000)
    def put(im,bank,high,x):
        d=pack(im)
        for y in range(112):a=bank<<16|(high+y)<<8|x;ram[a:a+64]=d[y*64:y*64+64]
    put(bg[0],0,0,0);put(bg[0],0,0x80,0);put(bg[0],0,0,64)
    put(bg[1],0,0,128);put(bg[2],0,0,192);put(bg[3],0,0x80,64)
    put(bg[0],0,0x80,128);put(bg[12],0,0x80,192);put(bg[16],1,0,0);put(bg['boss'],1,0,64)
    ram[0x7000:0x7010]=bytes(colours('room'));ram[0x7010:0x7020]=bytes(colours('boss'))
    (D/'BASE.DAT').write_bytes(ram)
    big,small=patches();fen=fence()
    ids={};table=[];data=bytearray();where={}
    def add(code,pal):
        im,l,t=sprite(code,'boss' if code in BOSS_CODES else 'room',pal);b=pack(im)
        if b not in where:where[b]=len(data);data.extend(b)
        table.append([where[b],im.shape[1]//2,im.shape[0],l,t])
    for code in CODES:
        if code==0x83 and False:continue
        ids[code]=len(table);add(code,FORCE.get(code))
        if code in TWO:table[-1][1]|=128;add(code,1)
        if code in PLAYER:add(code,0)             # the two colours of an invincible player
    top=max(ids)+1
    arr=lambda n,v:f'const uint8_t {n}[] PROGMEM={{'+','.join(str(int(x)&255) for x in v)+'};\n'
    (D/'base_assets.h').write_text('/* Generated by tools/base_assets.py */\n#pragma once\n#include <avr/pgmspace.h>\n'
        'typedef struct {uint16_t offset;uint8_t width,height;int8_t left,top;} BaseSprite;\n'
        f'#define BASE_CODES {top}\n'+arr('base_code_to_id',[ids.get(c,255) for c in range(top)])
        +'const BaseSprite base_sprite[] PROGMEM={'+','.join('{%d,%d,%d,%d,%d}'%tuple(t) for t in table)+'};\n'
        +arr('base_pixels',data)+arr('base_big',b''.join(map(pack,big)))+arr('base_small',b''.join(map(pack,small)))
        +arr('base_fence_tiles',b''.join(map(pack,fen)))
        +arr('base_medals',b''.join(map(pack,medals())))+arr('base_cycle',[dac(c) for k in('room','boss') for c in CYCLE[k]])+f'#define BASE_CYCLE_INDEX {MAP["room"][CYC]}\n')
    print('sprites',len(table),'pixels',len(data),'patches',len(big)*128+len(small)*32,'codes',top)
    preview(bg,big,small,fen,table,data)
def preview(bg,big,small,fen,table,data):
    P={k:np.array([((v&7)*255//7,(v>>3&7)*255//7,(v>>6)*255//3) for v in colours(k)],np.uint8) for k in MAP}
    sheet=np.zeros((560,560,3),np.uint8)+60
    for n,(k,im) in enumerate(bg.items()):sheet[n//4*116:n//4*116+112,n%4*132:n%4*132+128]=P['boss' if k=='boss' else 'room'][im]
    for n,im in enumerate(big):sheet[236:252,n*18:n*18+16]=P['room' if n<4 else 'boss'][im]
    for n,im in enumerate(small):sheet[256:264,n*10:n*10+8]=P['room'][im]
    for n,im in enumerate(fen):sheet[268:272,n*5:n*5+4]=P['room'][im]
    x=y=0;y=276
    for o,w,h,l,t in table:
        w&=127;b=np.frombuffer(bytes(data[o:o+w*h]),np.uint8).reshape(h,w);im=np.stack((b>>4,b&15),2).reshape(h,w*2)
        if x+w*2>556:x=0;y+=26
        sheet[y:y+h,x:x+w*2]=np.where(im[...,None]==0,60,P['room'][im]);x+=w*2+2
    Image.fromarray(sheet).resize((1680,1680),0).save(D/'assets.png')
if __name__=='__main__':export()
