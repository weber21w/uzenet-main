#!/usr/bin/env python3
"""Compare an emulated Mode-18 field with bg.png pixel for pixel.
usage: JNB_DUMPEVERY=N jnbsim game.hex FRAMES <m18_loading_raster addr> 1  (writes /tmp/dumps)
       FR=<frame> verify_frame.py game.elf [first_active_pno=36] [diff.png]
Sprites, gibs and the spring are masked out; everything else must match."""
import sys,struct,subprocess,os
from pathlib import Path
from PIL import Image
elf=sys.argv[1]
nm={l.split()[2]:int(l.split()[0],16)&0xfff for l in subprocess.run(['avr-nm',elf],capture_output=True,text=True).stdout.splitlines() if len(l.split())==3}
FR=os.environ.get('FR')
sram=open(f'/tmp/dumps/sram_{FR}.bin' if FR else '/tmp/dump_sram.bin','rb').read()
rows=open(f'/tmp/dumps/rows_{FR}.bin' if FR else '/tmp/dump_rows.bin','rb').read()
spi_base,w,h,cx,cy,fx,fy=struct.unpack_from('<IHHHHBB',sram,nm['rcproam_vm'])
def rgb332(r,g,b): return ((b>>6)<<6)|((g>>5)<<3)|(r>>5)
bg=Image.open(Path(__file__).resolve().parents[2]/'data'/'resources'/'png'/'bg.png').convert('RGB')
masks=[]
# sprites: M18Sprite 17 bytes? find size: x,y s16, w,h,ps,ms u8, pixels,mask,palette ptr, flags, view
SZ=4+4+6+2
base=nm['jnb_m18_sprites']
for i in range(4):
    x,y,ww,hh=struct.unpack_from('<hhBB',sram,base+i*SZ)
    if ww: masks.append((x-10,y-10,x+ww+10,y+hh+10))
gb=nm['jnb_gibs']
for i in range(5):
    x,y,t=struct.unpack_from('<hhB',sram,gb+i*8)
    if t!=0xff: masks.append((x-cx-2,y-cy-2,x-cx+10,y-cy+18))
# spring cells world (144..168, 216..232)
masks.append((144-cx,216-cy,168-cx,232-cy))
first=int(sys.argv[2]) if len(sys.argv)>2 else 36
bad=0;tot=0;badlines=set();samples=[]
for L in range(160):
    pno=first+L
    r=rows[pno*2032:(pno+1)*2032]
    for x in range(240):
        if any(a<=x<c and b<=L<d for a,b,c,d in masks): continue
        got=r[317+6*x+3]
        exp=rgb332(*bg.getpixel((cx+x,cy+L)))
        tot+=1
        if got!=exp:
            bad+=1; badlines.add(L)
            if len(samples)<8: samples.append((L,x,hex(got),hex(exp)))
print(f"cam=({cx},{cy}) fine=({fx},{fy}) compared {tot} px, mismatches {bad}, lines {sorted(badlines)[:20]} {samples}")
if len(sys.argv)>3:
    out=Image.new('RGB',(240*2+4,160))
    def col(v): return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
    for L in range(160):
        r=rows[(first+L)*2032:(first+L+1)*2032]
        for x in range(240):
            g=r[317+6*x+3]; e=rgb332(*bg.getpixel((cx+x,cy+L)))
            out.putpixel((x,L),col(g)); out.putpixel((244+x,L),col(e) if g==e else (255,0,255))
    out.resize((out.width*3,out.height*3),Image.NEAREST).save(sys.argv[3])
