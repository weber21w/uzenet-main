"""Run the original NES ROM with the port's own random numbers, then compare.

The NES advances $34 in its idle loop, so controller input alone can't repeat
it. Here FCEUX writes three bytes just before each logic field: the random
number ($34), the field counter ($1a) and, for groups of three soldiers, the
leftover scratch byte ($06). All come from the unmodified port, which needs no
test hooks, so the same inputs can also be replayed on the AVR build.
"""
import argparse,ctypes as C,json,os,subprocess,time
from pathlib import Path
from gameplay_types import Game
import compare_enemies as E
R=Path(__file__).resolve().parents[1];O=R/'build/jungle';D=O/'forced-random'
LUA=r'''
local root=ROOT
local names={'right','left','down','up','start','select','B','A'}
local w,r=memory.writebyte,memory.readbyte
emu.speedmode('nothrottle')
local plan={}
for line in io.lines(root..'/plan.txt') do
 local a={};for v in line:gmatch('%d+') do a[#a+1]=tonumber(v) end;plan[#plan+1]=a
end
local n,old,active,scratched=0,0,false,false
local out=assert(io.open(root..'/ram.bin','wb'))
local finished=false
memory.registerexec(0xc23b,function()
 if finished then return end
 if not active then
  if r(0x18)==5 and r(0x2c)==4 and r(0x30)==0 and r(0x1c)==0 and r(0x90)==1 and r(0x334)==48 and r(0x31a)==32 then active=true else return end
 end
 out:write(memory.readbyterange(0,0x800))
 n=n+1;local a=plan[n]
 if not a then finished=true;return end
 w(0xf1,a[1]);w(0xf5,a[2]);w(0x1a,(a[4]-1)%256);w(0x34,a[3]);scratched=false
end)
memory.registerexec(0xb747,function()
 if active and not scratched and plan[n] and r(0xb747)==0xe6 and r(0xb748)==6 and r(0xb749)==0x98 and r(0xb74a)==0x48 then w(0x06,plan[n][5]);scratched=true end
end)
for line in io.lines(root..'/boot-inputs.txt') do
 local pad={};for j=1,8 do pad[names[j]]=line:sub(j,j)~='.' end
 if not active then joypad.set(1,pad) end
 emu.frameadvance()
end
local guard=0
while not finished and guard<LIMIT do joypad.set(1,{});emu.frameadvance();guard=guard+1 end
out:close()
local f=assert(io.open(root..'/done','w'));f:write(n..' '..guard);f:close();emu.pause()
'''
def port(pads,lib):
    """Port states after every field, and the values its logic used."""
    g=Game.in_dll(lib,'jungle_game');C.c_uint8.in_dll(lib,'jungle_oracle').value=0
    lib.JungleGameTickPair.argtypes=[C.c_uint8]*2;lib.JungleGameStart(1)
    states=[bytes(g)];plan=[];old=0
    for pad in pads:
        lib.JungleGameTickPair(pad,0)
        plan.append((pad,pad&~old,g.rng&255,g.ticks&255,g.rng>>8));old=pad;states.append(bytes(g))
    return states,plan
def avr(path):
    """The same from a check_input_movie.py run: the real AVR program's memory."""
    b=path.read_bytes();n=C.sizeof(Game);assert not len(b)%n
    states=[b[i:i+n] for i in range(0,len(b),n)];plan=[];old=0
    for s in states[1:]:
        g=Game.from_buffer_copy(s);pad=g.old_pad
        plan.append((pad,pad&~old,g.rng&255,g.ticks&255,g.rng>>8));old=pad
    return states,plan
def capture(plan):
    D.mkdir(exist_ok=True);(D/'plan.txt').write_text('\n'.join(' '.join(map(str,p)) for p in plan)+'\n')
    rows=[s.split('|')[2] for s in (R/'assets/mars608,aiqiyou-contraj-1p.fm2').read_text().splitlines() if s.startswith('|')]
    (D/'boot-inputs.txt').write_text('\n'.join(rows[:450])+'\n')
    (D/'capture.lua').write_text(LUA.replace('ROOT',json.dumps(str(D))).replace('LIMIT',str(len(plan)*2+3000)))
    shim=D/'path.so';subprocess.run(['cc','-shared','-fPIC','-O2',str(R/'tools/fceux_path_compat.c'),'-o',str(shim)],check=True)
    done=D/'done';done.unlink(missing_ok=True)
    env=dict(os.environ,QT_QPA_PLATFORM='offscreen',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',FCEUX_HOME=str(D),LD_PRELOAD=str(shim))
    with (D/'emulator.log').open('w') as log:
        p=subprocess.Popen(['/usr/games/fceux','--videoDriver','1','--opengl','0','--newppu','0','--no-config','1','--sound','0','--loadlua',str(D/'capture.lua'),str(R/'assets/Contra (USA).nes')],env=env,cwd=R,stdout=log,stderr=log)
        try:
            end=time.monotonic()+400
            while not done.exists() and p.poll() is None and time.monotonic()<end:time.sleep(.1)
            if not done.exists():raise RuntimeError((D/'emulator.log').read_text()[-3000:])
        finally:p.kill();p.wait(timeout=5)
    b=(D/'ram.bin').read_bytes();print('capture',done.read_text(),len(b)//2048,'states')
    return [b[i:i+2048] for i in range(0,len(b),2048)]
def compare(states,nes,show=()):
    first={};count={}
    for k in range(1,min(len(states),len(nes))):
        g=Game.from_buffer_copy(states[k]);m=nes[k]
        # Compare until either side leaves play (boss beaten or game over).
        if m[0x3b] or g.boss_timer or g.boss_phase or g.player.state==2 or m[0x18]!=5 or m[0x2c]!=4:
            print('  stopped at',k,'| NES boss beaten',m[0x3b],'player state',m[0x90],'lives',m[0x32],'| port boss',g.boss_phase,g.boss_timer,'player state',g.player.state,'lives',g.lives,'camera',g.camera,cam);break
        cam=m[0x64]*256+m[0xfd];en=E.nes_enemies(m)
        def miss(name,a,b):
            if a!=b:
                first.setdefault(name,(k,'port',a,'nes',b));count[name]=count.get(name,0)+1
        miss('camera',g.camera,cam)
        if m[0x90]:
            miss('player',(g.player.x-g.camera,g.player.y&255),(m[0x334],m[0x31a]))
            miss('alive',g.player.state==0,m[0x90]==1)
            miss('weapon',g.player.weapon|(16 if g.player.rapid else 0),m[0xaa])
            miss('lives',g.lives,m[0x32])
        miss('generator',(g.gen_routine,g.generation,g.gen_count),(m[0x79],m[0x7a],m[0x196]))
        miss('soldiers',sorted((e.x-g.camera,e.y) for e in g.enemies if e.state==1 and not e.attributes&176 and not e.turns&64),
            sorted((x-cam,y) for t,x,y,r,i in en if t==5 and r<=4))
        miss('enemy shots',sorted((b.x-g.camera,b.y) for b in list(g.bullets)[10:] if b.active&63 in(2,4)),
            sorted((x-cam,y) for t,x,y,r,i in en if t==1 and r<=3))
        miss('gun health',sorted((e.x-g.camera,e.vy) for e in g.enemies if e.state==1 and e.attributes&176==32 and e.turns),
            sorted((x-cam,m[0x578+i]) for t,x,y,r,i in en if t==4 and 2<=r<=6))
        kind=lambda k:[e for e in g.enemies if e.state==1 and e.attributes&176==k]
        miss('snipers',sorted((e.x-g.camera,e.y) for e in kind(128)),sorted((x-cam,y) for t,x,y,r,i in en if t==6 and r<=4))
        miss('gun aim',sorted((e.x-g.camera,e.xf) for e in kind(32) if e.turns in(3,4)),sorted((x-cam,m[0x5b8+i]) for t,x,y,r,i in en if t==4 and r in(4,5)))
        miss('turret aim',sorted((e.y,e.xf) for e in kind(16) if e.turns==3),sorted((y,m[0x5b8+i]) for t,x,y,r,i in en if t==7 and r==4))
        miss('capsules and items',sorted((e.x-g.camera,e.y&255) for e in kind(144) if e.turns!=3),sorted((x-cam,y) for t,x,y,r,i in en if t in(0,3)))
        if k in show:
            print('   port slots',[(i,v) for i,v in enumerate(g.slots) if v][::-1])
            print(k,'port',cam,[(i,e.state,e.attributes,e.x-g.camera,e.y,e.vx,e.vy,e.timer,e.turns) for i,e in enumerate(g.enemies) if e.state],[(b.active,b.x-g.camera,b.y) for b in g.bullets if b.active])
            print('   nes',[(i,t,r,x-cam,y,m[0x538+i],m[0x578+i],m[0x5a8+i]) for t,x,y,r,i in en],[(m[0x388+i],m[0x3c8+i],m[0x3b8+i]) for i in range(16) if m[0x388+i]])
    return k,first,count
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('inputs',nargs='*');p.add_argument('--show',default='');p.add_argument('--avr',action='store_true');a=p.parse_args()
    files=a.inputs or [str(O/f'movie-test/jungle-0-inputs.json')]+[str(O/f'movie-test2/jungle-{i}-inputs.json') for i in range(3)]
    lib=E.build();report={}
    show=range(*map(int,a.show.split(':'))) if a.show else ()
    for f in files:
        pads=[q[0]&~48 for q in json.loads(Path(f).read_text())]
        states,plan=avr(Path(str(f).replace('jungle-','avr-').replace('-inputs.json','/avr-states.bin'))) if a.avr else port(pads,lib)
        nes=capture(plan);n,first,count=compare(states,nes,show)
        print(f,'compared',n);[print('  ',k,count[k],'fields, first',v) for k,v in first.items()];report[f]=dict(fields=n,first=first,count=count)
    (D/('avr-report.json' if a.avr else 'report.json')).write_text(json.dumps(report,indent=1)+'\n')
