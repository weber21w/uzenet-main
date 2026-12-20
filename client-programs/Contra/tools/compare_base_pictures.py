"""Show the same moments of the same Base 1 game on the NES and on the port and count
the pixels that differ. The NES picture is halved by taking the top left pixel."""
import sys,subprocess
from pathlib import Path
import numpy as np
from PIL import Image
import compare_base as N, base_assets as G
from base_core import Core
from check_base import Run,D,E
AT=[int(v) for v in sys.argv[1:]] or [60,200,480,530,560,600,1000,1400,1800,2300]
c=Core();ram=N.start();end=max(AT)+12
plan,states,_=N.play(c,ram,end,2,0x13)
# NES: keep the screen of every field near a wanted one
keep="local want={"+','.join(f'[{k}]=true' for k in AT)+"}\n"
N.LUA=N.LUA.replace("local guard=0",keep+"local guard=0").replace("while not finished and guard<LIMIT do joypad.set(1,{});emu.frameadvance();guard=guard+1 end",
"""while not finished and guard<LIMIT do joypad.set(1,{});emu.frameadvance();guard=guard+1
 for k in pairs(want) do if n>=k-6 and n<=k+2 then local f=assert(io.open(root..'/screen-'..k..'-'..(n-k+6)..'.gd','wb'));f:write(gui.gdscreenshot(true));f:close() end end end""")
for f in D.glob('screen-*.gd'):f.unlink()
nes=N.capture(plan)
PAL=np.array(G.RGB,int)
def screen(p):
    b=p.read_bytes();w=b[2]<<8|b[3];h=b[4]<<8|b[5]
    a=np.frombuffer(b[11:],np.uint8).reshape(h,w,4)[:,:,1:].astype(int)
    if h==240:a=a[8:232]
    ix=((a[:,:,None,:]-PAL)**2).sum(3).argmin(2)
    return ix[::2,::2]
DAC=np.array([G.dac(i) for i in range(64)])
r=Run();a=r.a;y=r.sym
def cell(ad):
    if ad in c.info['single']:return y[f'nes_{ad:03x}']
    for k,v in c.info['kinds'].items():
        for s,f in v['fields'].items():
            if 0<=ad-int(s,16)<v['count']:return y[f'nes_{k}']+f+(ad-int(s,16))*v['stride']
def done():a.command('STEP_INTO');a.command('RUN_TO %d'%(r.code['BaseLogicDone']//2));a.wait()
def port():
    """the buffer on screen, as colour bytes"""
    high=r.ram('video_row_base');b=a.memory('SPIRAM',high<<8,112*256);p=np.frombuffer(a.memory('SRAM',y['jungle_palette'],16),np.uint8)
    v=np.frombuffer(b,np.uint8).reshape(112,256)[:,:64]
    return p[np.stack((v>>4,v&15),2).reshape(112,128)]
def rgb(v):
    v=v.astype(int);return np.stack(((v&7)*255//7,(v>>3&7)*255//7,(v>>6)*255//3),-1).astype(np.uint8)
try:
    done()
    for ad in c.map:
        p=cell(ad)
        if p:a.command(f'WRITE_MEM SRAM {p} {states[0][ad]}')
    sheet=Image.new('RGB',(3*260,len(AT)*228))
    for k in range(end-8):
        a.command(f'WRITE_MEM SRAM {cell(0xb0)} 128');a.command(f'WRITE_MEM SRAM {cell(0xaa)} 19')
        if k==0 or plan[k][0]!=plan[k-1][0]:r.pads(plan[k][0])
        done()
        if k in AT:
            mine=port();best=None
            for j in range(0,9):
                f=D/f'screen-{k}-{j}.gd'
                if f.exists():
                    t=DAC[screen(f)].astype(np.uint8)
                    if states[k][0x64]==5:t=np.vstack((t[4:],mine[108:]))   # the boss room hangs 8 lines lower
                    d=t!=mine
                    if best is None or d.sum()<best[0]:best=(int(d.sum()),j,t,d)
            print('field',k,'room',states[k][0x64],'walk',states[k][0x65],'pixels that differ',best[0],'of 14336; NES screen',best[1],'fields on',flush=True)
            n=AT.index(k)
            for m,im in enumerate((rgb(best[2]),rgb(mine),np.repeat((best[3]*255).astype(np.uint8)[...,None],3,2))):
                sheet.paste(Image.fromarray(im).resize((256,224),0),(m*260,n*228))
    sheet.save(D/'pictures.png')
finally:r.close()
