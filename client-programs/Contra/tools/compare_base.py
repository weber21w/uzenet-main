"""Play Base 1 on the translated code (real AVR instructions, run on the host) and
on the original ROM with the same inputs and random numbers; compare every game
variable after every field."""
import argparse,json,os,random,subprocess,sys,time
from pathlib import Path
from base_core import Core,R,J
D=J/'base'
LUA=r'''
local root=ROOT
local names={'right','left','down','up','start','select','B','A'}
local w,r=memory.writebyte,memory.readbyte
emu.speedmode('nothrottle')
local plan={}
for line in io.lines(root..'/plan.txt') do
 local a={};for v in line:gmatch('%d+') do a[#a+1]=tonumber(v) end;plan[#plan+1]=a
end
local n,active,finished=0,false,false
local out=assert(io.open(root..'/ram.bin','wb'))
memory.registerexec(0xc23b,function()
 if finished then return end
 if not active then
  if r(0x18)==5 and r(0x2c)==0 and r(0x1c)==0 then w(0x30,1) end
  if r(0x18)==5 and r(0x2c)==4 and r(0x30)==1 and r(0x1c)==0 then
   active=true;if TWO then w(0x22,1);w(0x39,0);w(0x33,r(0x32)) end
  else return end
 end
 if SOUNDLOG then SOUNDLOG() end
 out:write(memory.readbyterange(0,0x800))
 n=n+1;local a=plan[n]
 if not a then finished=true;return end
 w(0xf1,a[1]);w(0xf5,a[2]);w(0xf2,a[3]);w(0xf6,a[4]);w(0x34,a[5])
 for k=6,#a-1,2 do w(a[k],a[k+1]) end
end)
if SOUND then
 local log=assert(io.open(root..'/sound.txt','w'));log:setvbuf('line')
 local function state() local s=memory.readbyterange(0x100,0x84);return (s:gsub('.',function(c) return string.format('%02x',c:byte()) end)) end
 memory.registerexec(0x80d5,function() if active and not finished and r(0x80d5)==0x20 and r(0x80d6)==0x9f then log:write('S ',n,' ',r(0x25),' ',r(0x194),' ',state(),'\n') end end)
 memory.registerexec(0x879b,function() if active and not finished and r(0x879b)==0x8d and r(0x879c)==0x22 then log:write('P ',n,' ',memory.getregister('a'),' ',r(0x7ed),'\n') end end)
 SOUNDLOG=function() local q=sound.get().rp2a03;log:write(string.format('A %d %.4f %d %.4f %d %.4f %d %.4f %d\n',n,q.square1.volume,q.square1.regs.frequency,q.square2.volume,q.square2.regs.frequency,q.triangle.volume,q.triangle.regs.frequency,q.noise.volume,q.noise.regs.frequency)) end
 memory.registerwrite(0x4000,0x16,function(a,k,v) if active and not finished and a~=0x4014 then log:write('W ',n,' ',a-0x4000,' ',v,'\n') end end)
end
for line in io.lines(root..'/boot-inputs.txt') do
 local pad={};for j=1,8 do pad[names[j]]=line:sub(j,j)~='.' end
 if not active then joypad.set(1,pad) end
 emu.frameadvance()
end
local guard=0
while not finished and guard<LIMIT do joypad.set(1,{});emu.frameadvance();guard=guard+1 end
out:close()
if SHOT then gui.savescreenshotas(root..'/nes.png');emu.frameadvance() end
local f=assert(io.open(root..'/done','w'));f:write(n..' '..guard);f:close();emu.pause()
'''
def capture(plan,two=False,shot=False,sound=False):
    D.mkdir(exist_ok=True);(D/'plan.txt').write_text('\n'.join(' '.join(map(str,p)) for p in plan)+'\n')
    rows=[s.split('|')[2] for s in (R/'assets/mars608,aiqiyou-contraj-1p.fm2').read_text().splitlines() if s.startswith('|')]
    (D/'boot-inputs.txt').write_text('\n'.join(rows[:450])+'\n')
    (D/'capture.lua').write_text(LUA.replace('ROOT',json.dumps(str(D))).replace('LIMIT',str(len(plan)*2+3000)).replace('TWO',str(two).lower()).replace('SHOT',str(shot).lower()).replace('SOUND',str(sound).lower()))
    shim=D/'path.so';subprocess.run(['cc','-shared','-fPIC','-O2',str(R/'tools/fceux_path_compat.c'),'-o',str(shim)],check=True)
    done=D/'done';done.unlink(missing_ok=True)
    env=dict(os.environ,QT_QPA_PLATFORM='offscreen',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',FCEUX_HOME=str(D),LD_PRELOAD=str(shim))
    with (D/'emulator.log').open('w') as log:
        p=subprocess.Popen(['/usr/games/fceux','--videoDriver','1','--opengl','0','--newppu','0','--no-config','1','--sound','0','--loadlua',str(D/'capture.lua'),str(R/'assets/Contra (USA).nes')],env=env,cwd=R,stdout=log,stderr=log)
        try:
            end=time.monotonic()+400
            while not done.exists() and p.poll() is None and time.monotonic()<end:time.sleep(.05)
            if not done.exists():raise RuntimeError((D/'emulator.log').read_text()[-3000:])
        finally:p.kill();p.wait(timeout=5)
    b=(D/'ram.bin').read_bytes()
    return [b[i:i+2048] for i in range(0,len(b),2048)]
def start(two=False):
    f=D/f'start-{1+two}.bin'
    if not f.exists():f.write_bytes(capture([(0,)*5],two)[0])
    return f.read_bytes()
RIGHT,LEFT,DOWN,UP,START,SELECT,FIRE,JUMP=1,2,4,8,16,32,64,128
def bot(c,k,rnd,state,p=0):
    """Walk under something worth shooting and shoot; walk in when the room is open."""
    boss=c[0x40]&128;pad=FIRE if k%6<2 else 0
    if state.setdefault('hold',[0,0])[1]<=0:
        targets=[c[0x33e+s] for s in range(16) if c[0x4b8+s] and c[0x528+s] in(8,10,16,19,20)]
        state['hold']=[rnd.choice(targets or [128]),rnd.randrange(20,90)];state['dodge']=rnd.random()
    state['hold'][1]-=1;x=c[0x334+p];t=state['hold'][0]
    if c[0x37]&128 and not boss:return UP
    if x<t-5:pad|=RIGHT
    elif x>t+5:pad|=LEFT
    elif state['dodge']<.15 and not boss:pad|=DOWN
    if boss and rnd.random()<.9 and not pad&3:pad|=UP
    if state['dodge']>.6 and k%40<3:pad|=JUMP
    return pad
def play(core,ram,fields,seed,weapon=None,barrier=True,two=False):
    rnd=random.Random(seed);core.load(ram);plan=[];states=[{a:core[a] for a in core.map}];old=[0,0];st=[{},{}];worst=0
    for k in range(fields):
        pads=[bot(core,k,rnd,st[0]),bot(core,k+3,rnd,st[1],1) if two else 0]
        rng=rnd.randrange(256);extra=[]
        if barrier:extra+=[0xb0,0x80]+([0xb1,0x80] if two else [])
        if weapon is not None:extra+=[0xaa,weapon]+([0xab,weapon] if two else [])
        if 0x34 in core.map:core[0x34]=rng
        for a,v in zip(extra[::2],extra[1::2]):core[a]=v
        worst=max(worst,core.tick(*pads))
        plan.append((pads[0],pads[0]&~old[0],pads[1],pads[1]&~old[1],rng,*extra));old=pads
        states.append({a:core[a] for a in core.map})
        if core[0x2c] not in(4,8,9,10):break
    return plan,states,worst
# scratch cells and picture-update state that hold no game state between fields
IGNORE=set(range(0x18))|{0x21,0x34,0x74,0x8c,0x8d,0xf1,0xf2,0xf5,0xf6}|set(range(0x42,0x48))|{0x48,0x83,0x60,0x62,0x63,0x66,0x67,0xff}|set(range(0x302,0x30a))|set(range(0x31c,0x324))|set(range(0x336,0x33e))|set(range(0x350,0x358))
def compare(states,nes,stop=12,show=True):
    names={}
    for l in (R.parent/'assets/nes-contra-us-main/src/ram.asm').read_text().splitlines():
        if l.startswith('.export') and '$' in l:names[int(l.split('$')[1],16)]=l.split()[1]
    def name(a):
        b=max((x for x in names if x<=a),default=0);return f'{names.get(b,"?")}+{a-b}'
    bad={}
    for k in range(min(len(states),len(nes))):
        for a,v in states[k].items():
            if a not in IGNORE and nes[k][a]!=v and a not in bad:bad[a]=(k,v,nes[k][a])
    if show:
        for a,(k,v,n) in sorted(bad.items(),key=lambda q:q[1])[:stop]:print(f'   {k}: {a:03x} {name(a)} port {v:02x} nes {n:02x}')
    return bad
if __name__=='__main__':
    q=argparse.ArgumentParser();q.add_argument('--fields',type=int,default=3000);q.add_argument('--seed',type=int,default=1);q.add_argument('--weapon',type=lambda v:int(v,16));q.add_argument('--mortal',action='store_true');q.add_argument('--two',action='store_true');a=q.parse_args()
    c=Core();ram=start(a.two)
    plan,states,worst=play(c,ram,a.fields,a.seed,a.weapon,not a.mortal,a.two)
    rooms=sorted({s[0x64] for s in states});print('fields',len(plan),'rooms',rooms,'routine',states[-1][0x2c],'lives',states[-1][0x32],'max cycles',worst)
    nes=capture(plan,a.two);bad=compare(states,nes);print('captured',len(nes),'variables that ever differ',len(bad),'of',len(c.map))
