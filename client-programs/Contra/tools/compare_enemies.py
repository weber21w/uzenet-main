"""Free-run the host gameplay on a recorded NES movie and report where enemies,
soldier generation and the player first leave the NES RAM trace. $34 and the
frame counter come from the trace; everything else is the port's own state."""
import argparse,csv,ctypes as C,json,subprocess,sys
from collections import Counter
from pathlib import Path
from gameplay_types import Game
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
M=next(p for p in (O,R.parent/'build/jungle') if (p/'movie-test').exists())
LIVE={3:2,0:3,6:5,4:6,7:5,2:6}
TYPES={'capsules':(3,144),'items':(0,144),'snipers':(6,128),'guns':(4,32),'turrets':(7,16),'pillboxes':(2,48)}
def ram_of(movie):
    d=M/movie;out={}
    for name,start in (('nes-ram.bin',0),('nes-ram-2100.bin',2100),('nes-ram-81740.bin',81740),('jungle-ram.bin',1540)):
        if (d/name).exists():
            b=(d/name).read_bytes()
            for i in range(len(b)//2048):out[start+i]=memoryview(b)[i*2048:i*2048+2048]
    return out
def build():
    f=O/'compare-host.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-DJUNGLE_HOST','-I'+str(R/'src'),'-I'+str(O),str(R/'src/gameplay.c'),'-o',str(f)],check=True)
    return C.CDLL(str(f))
def nes_enemies(m):
    cam=m[0x64]*256+m[0xfd];v=[]
    for i in range(15,-1,-1):
        if m[0x4b8+i]:v.append((m[0x528+i]&0x3f,cam+m[0x33e+i],m[0x324+i],m[0x4b8+i],i))
    return v
def random_at(prev,m):
    """The idle loop may advance $34 again between the dump and the NMI. On a
    spawn field, choose the step that explains what the NES then spawned."""
    r=prev[0x34]
    if prev[0x79]==2 and m[0x79]==0:
        new=[i for i in range(7) if m[0x4b8+i]==1 and m[0x528+i]==5 and not prev[0x4b8+i]]
        if new:
            for j in range(4):
                q=(r+j*prev[0x1a])&255
                group=bool(m[0x68]) and not q&3
                if group==(len(new)==3) and (group or (m[0x5a8+new[0]]&2)==((q+m[0x1a])&2)):return q
    return jump_at(prev,m,r)
def jump_at(prev,m,r):
    """Likewise, recover the step that explains a ledge jump (Y velocity)."""
    for i in range(16):
        if m[0x528+i]!=5 or m[0x4b8+i]!=3 or prev[0x4b8+i]!=3 or prev[0x4e8+i] or m[0x4e8+i] not in(0xfe,0xff):continue
        for j in range(4):
            q=(r+j*prev[0x1a])&3;low=q==2
            if m[0x31a]>=m[0x324+i]+16:low=q!=1
            if low==(m[0x4e8+i]==0xff):return (r+j*prev[0x1a])&255
    return r
def scratch_at(prev,m):
    """$06 is leftover scratch; recover its low bits from a spawned group."""
    if prev[0x79]==2 and m[0x79]==0:
        new={m[0x5a8+i]>>4:m[0x5a8+i]&2 for i in range(7) if m[0x4b8+i]==1 and m[0x528+i]==5 and not prev[0x4b8+i]}
        for s in range(4):
            if all(((s+3-k)&2)==v for k,v in new.items()):return s
    return 0
def feed(lib,ram,f):
    """Give the host build the NES values that controller input can't reproduce."""
    prev,m=ram[f-1],ram[f]
    for name,value in (('',1),('_random',random_at(prev,m)),('_frame',m[0x1a]),('_scratch',scratch_at(prev,m))):
        C.c_uint8.in_dll(lib,'jungle_oracle'+name).value=value
def lagged(ram,f):
    """The NES sometimes overruns one field: it repeats state and reads no input."""
    v=[ram[i][0x1a] if i in ram else None for i in range(f-2,f+2)]
    return None not in v and v[0]!=v[1]==v[2]!=v[3]
def run(lib,movie,segment,oracle=True,verbose=0,reset=()):
    cap=json.loads((M/movie/'capture.json').read_text())['jungle_segments'][segment];ram=ram_of(movie)
    g=Game.in_dll(lib,'jungle_game');start=cap['native_start_frame']
    inputs=json.loads((M/movie/cap['input_file']).read_text())
    lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8];lib.JungleGameStart(cap['players'])
    on=C.c_uint8.in_dll(lib,'jungle_oracle');rnd=C.c_uint8.in_dll(lib,'jungle_oracle_random');fc=C.c_uint8.in_dll(lib,'jungle_oracle_frame');on.value=oracle;sc=C.c_uint8.in_dll(lib,'jungle_oracle_scratch')
    first={};n=0
    # A button already held when the trace starts is not a new press.
    g.old_pad,g.old_pad2=inputs[0]
    for k,(p0,p1) in enumerate(inputs):
        f=start+k;m=ram.get(f);prev=ram.get(f-1)
        if m is None or prev is None:break
        if lagged(ram,f):continue
        rnd.value=random_at(prev,m);fc.value=m[0x1a];sc.value=scratch_at(prev,m)
        lib.JungleGameTickPair(p0,p1);n=k+1
        cam=m[0x64]*256+m[0xfd]
        def miss(name,a,b):
            if a!=b and name not in first:first[name]=(f,'port',a,'nes',b)
        miss('camera',g.camera,cam)
        if m[0x90]:miss('player',(g.player.x-g.camera,g.player.y&255),(m[0x334],m[0x31a]))
        miss('alive',g.player.state==0,m[0x90]==1)
        miss('weapon',g.player.weapon|(16 if g.player.rapid else 0),m[0xaa])
        if not m[0x3b]:miss('generator',(g.gen_routine,g.generation,g.gen_count),(m[0x79],m[0x7a],m[0x196]))
        a=sorted((e.x-g.camera,e.y) for e in g.enemies if e.state==1 and not e.attributes&176)
        b=sorted((x-cam,y) for t,x,y,r,i in nes_enemies(m) if t==5 and r<=4)
        miss('soldiers',a,b)
        a=sorted((b.x-g.camera,b.y) for b in g.bullets if b.active&127 in(2,4))
        b=sorted((x-cam,y) for t,x,y,r,i in nes_enemies(m) if t==1 and r<=2)
        miss('hostile',a,b)
        for name,(nt,kind) in TYPES.items():
            a=sorted((e.x-g.camera,e.y) for e in g.enemies if e.state==1 and e.attributes&176==kind and (e.turns or kind==128 and e.y&15==4 or kind==144) and (kind!=144 or e.turns in((128,) if nt else (0,1))))
            b=sorted((x-cam,y) for t,x,y,r,i in nes_enemies(m) if t==nt and 2<=r<=LIVE[nt])
            miss(name,a,b)
        miss('bullets',sorted((b.x-g.camera,b.y) for b in g.bullets if b.active in(1,5) or b.active&16),sorted((m[0x3c8+i],m[0x3b8+i]) for i in range(16) if m[0x388+i] and m[0x438+i]==1))
        if verbose and f>=verbose and f<verbose+40:print(f,'P',g.player.x-g.camera,g.player.y,a,'N',m[0x334],m[0x31a],[(t,x-cam,y,r,i) for t,x,y,r,i in nes_enemies(m)],'gen',(g.gen_routine,g.generation,g.gen_count),(m[0x79],m[0x7a],m[0x196]),'scroll',m[0x68],'rnd',m[0x34])
    return n,first
def show(lib,movie,seg,lo,hi):
    """Print both games' enemies and player bullets, for tracing one mismatch."""
    cap=json.loads((M/movie/'capture.json').read_text())['jungle_segments'][seg];ram=ram_of(movie)
    g=Game.in_dll(lib,'jungle_game');inputs=json.loads((M/movie/cap['input_file']).read_text())
    lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8];lib.JungleGameStart(cap['players']);g.old_pad,g.old_pad2=inputs[0]
    on,rnd,fc=[C.c_uint8.in_dll(lib,n) for n in('jungle_oracle','jungle_oracle_random','jungle_oracle_frame')];on.value=1;sc=C.c_uint8.in_dll(lib,'jungle_oracle_scratch')
    for k,(a,b) in enumerate(inputs):
        f=cap['native_start_frame']+k
        if f>hi:break
        if lagged(ram,f):continue
        m=ram[f];rnd.value=random_at(ram[f-1],m);fc.value=m[0x1a];sc.value=scratch_at(ram[f-1],m);lib.JungleGameTickPair(a,b)
        if f<lo:continue
        c=g.camera;n=m[0x64]*256+m[0xfd]
        print(f,'cam',c,n,'pad',a,'P',g.player.x-c,g.player.y,g.player.state,g.player.invincible,m[0x334],m[0x31a],m[0x90],'rnd',rnd.value)
        print('  port',[(i,e.state,hex(e.attributes),e.x-c,e.y,e.vx,e.vy,e.xf,e.yf,e.timer,e.turns) for i,e in enumerate(g.enemies) if e.state],'B',[(b.active,b.x-c,b.y,b.xf,b.yf) for b in g.bullets if b.active])
        print('  nes ',[(i,t,r,x-n,y,m[0x538+i],m[0x578+i],hex(m[0x598+i]),hex(m[0x5a8+i])) for t,x,y,r,i in nes_enemies(m)],'B',[(m[0x388+i],m[0x3c8+i],m[0x3b8+i]) for i in range(16) if m[0x388+i]])
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--verbose',type=int,default=0);p.add_argument('--only');a=p.parse_args();lib=build()
    for movie,segment in (('movie-test',0),('movie-test2',0),('movie-test2',1),('movie-test2',2)):
        if a.only and a.only!=f'{movie}:{segment}':continue
        n,first=run(lib,movie,segment,verbose=a.verbose);print(movie,segment,'frames',n)
        for k,v in sorted(first.items(),key=lambda q:q[1][0]):print('  ',k,v)
