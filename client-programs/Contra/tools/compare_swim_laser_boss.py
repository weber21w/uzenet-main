"""Run one solo game on the port and on the original ROM: swim, shoot the laser,
beat the boss and walk into the tunnel. Both sides get the same inputs, the
same random numbers, a laser and an invincible player.

Compared every field: player position and NES sprite number, every laser piece,
and, after the boss, the automatic walk up to the point the player disappears."""
import ctypes as C,json,sys
import compare_forced_random as F
import compare_enemies as E
from gameplay_types import Game
SHOW=range(*map(int,sys.argv[1].split(':'))) if len(sys.argv)>1 else ()
R,L,D,U,FIRE,JUMP=1,2,4,8,64,128
def script():
    """Into the lake, around in it with every aim, and out again."""
    s=[]
    def hold(pad,n):s.extend([pad]*n)
    hold(0,60);hold(R,20);hold(0,5)
    for aim in (R,R|U,U,L|U,L,0):  # beam on land
        hold(aim,3);hold(aim|FIRE,2);hold(aim,40)
    hold(R|FIRE,70);hold(0,20)
    hold(L,90)                      # off the left edge of the ledge
    for _ in range(3):hold(D,3);hold(D|JUMP,2);hold(0,50)
    hold(0,40)
    for aim in (0,R,R|U,U,L|U,L):   # swim, aim and shoot
        hold(aim,12);hold(aim|FIRE,2);hold(aim,30)
    for aim in (D,D|R,D|L):         # duck, and try to shoot
        hold(aim,10);hold(aim|FIRE,4);hold(aim,10)
    hold(0,10)
    return s
def search(lib,g,k):
    """Inputs from here to the boss screen, in steps of 12 fields, without dying."""
    start=bytes(g);stack=[(start,())];tried=set();deaths=g.deaths
    while stack:
        state,path=stack.pop();options=[]
        for jump in (0,1):
            C.memmove(C.byref(g),state,len(state))
            for n in range(12):
                q=R|(FIRE if (k+len(path)*12+n)%8<2 else 0)|(JUMP if jump and n<2 else 0)
                g.player.weapon=4;g.player.barrier=1000;lib.JungleGameTickPair(q,0)
            if g.deaths>deaths or g.player.y>=224:continue
            if g.camera==3072 and g.player.x>=3160:
                C.memmove(C.byref(g),start,len(start))
                return [R|(FIRE if (k+i*12+n)%8<2 else 0)|(JUMP if v and n<2 else 0) for i,v in enumerate(path+(jump,)) for n in range(12)]
            key=(g.player.x,g.player.y,g.player.vy,g.player.jump)
            if key not in tried:tried.add(key);options.append((bytes(g),path+(jump,)))
        stack.extend(options)
    raise SystemExit('No way to the boss found')
def run():
    lib=E.build();g=Game.in_dll(lib,'jungle_game');C.c_uint8.in_dll(lib,'jungle_oracle').value=0
    lib.JungleGameTickPair.argtypes=[C.c_uint8]*2;lib.JunglePlayerPose.argtypes=[C.c_void_p,C.c_uint8];lib.JunglePlayerPose.restype=C.c_uint8
    lib.JungleGameStart(1);todo=script();states=[bytes(g)];poses=[None];plan=[];old=0;done=0;route=[]
    while done<30 and len(plan)<9000:
        k=len(plan)
        if k<len(todo):pad=todo[k]
        else:
            # Run right and shoot, jumping where a depth-first search found it works.
            if g.camera==3072 and g.player.x>=3160:
                # Guns and door sit at different heights: aim up, jump, level.
                pad=(R|U,R,0)[k//64%3]|(FIRE if k%16<2 else 0)|(JUMP if k//64%3==1 and k%32==4 else 0)
            else:
                if not route:route=search(lib,g,k)
                pad=route.pop(0)
        g.player.weapon=4;g.player.rapid=0;g.player.barrier=1000
        lib.JungleGameTickPair(pad,0)
        plan.append((pad,pad&~old,g.rng&255,g.ticks&255,g.rng>>8));old=pad
        states.append(bytes(g));poses.append(lib.JunglePlayerPose(C.byref(g.player),g.old_pad))
        done+=g.boss_phase==9
    return states,poses,plan
if __name__=='__main__':
    states,poses,plan=run();g=Game.from_buffer_copy(states[-1])
    print('port fields',len(plan),'boss phase',g.boss_phase,'camera',g.camera,'x',g.player.x,'deaths',g.deaths)
    F.D=F.O/'swim-laser-boss'
    poke="w(0x34,a[3]);w(0xaa,4);w(0xb0,0x80);";assert F.LUA.count('w(0x34,a[3]);')==1
    F.LUA=F.LUA.replace('w(0x34,a[3]);',poke)
    nes=F.capture(plan);first={};count={};seen=set();segs=0;info={}
    for k in range(1,min(len(nes),len(states))):
        g=Game.from_buffer_copy(states[k]);m=nes[k];p=g.player;cam=m[0x64]*256+m[0xfd]
        def miss(n,a,b):
            if a!=b:first.setdefault(n,(k,'port',a,'nes',b));count[n]=count.get(n,0)+1
        if m[0x3b] and 'nes boss' not in info:info['nes boss']=k
        if g.boss_timer and 'port boss' not in info:info['port boss']=k
        for n,v in (('seq',m[0x2c]),('end',m[0x2d])):
            if info.get('last'+n)!=v:info['last'+n]=v;print('  NES',n,v,'at',k,'| port phase',g.boss_phase,g.boss_timer,g.gen_screen,'x',p.x-g.camera,'nes x',m[0x334],m[0x31a])
        miss('camera',g.camera,cam)
        hidden=m[0xba];miss('hidden',p.x>=3328,bool(hidden))
        if hidden or p.x>=3328:continue
        miss('player',(p.x-g.camera,p.y),(m[0x334],m[0x31a]))
        sprite=m[0xd6];pose=0x73 if poses[k]==0x1e else poses[k]
        if p.water:miss('swimming sprite',(pose,p.facing),(sprite,m[0xd8]>>6&1));seen.add(pose)
        else:miss('other sprite',pose,sprite)
        if not p.water and not p.state:miss('recoil timer',max(p.timer-1,0),m[0xce])
        a=sorted((b.x-g.camera,b.y) for b in list(g.bullets)[:4] if b.active==5)
        b=sorted((m[0x3c8+i],m[0x3b8+i]) for i in range(4) if m[0x388+i] and m[0x438+i]==1);segs+=len(b)
        miss('laser pieces',a,b)
        if k in SHOW:print(k,'port',p.x-g.camera,p.y,p.vy,p.water,p.timer,hex(pose),p.aim,a,'phase',g.boss_phase,g.boss_timer,'| nes',m[0x334],m[0x31a],m[0xb2],m[0xcc],m[0xce],hex(sprite),b,'pad',m[0xf1],[(e.state,e.attributes,e.x-g.camera,e.y) for e in g.enemies if e.state],[(m[0x528+i],m[0x4b8+i],m[0x33e+i],m[0x324+i]) for i in range(16) if m[0x4b8+i]])
    print(info);print('fields',k,'swimming sprites seen',sorted(map(hex,seen)),'laser pieces',segs)
    for n,v in first.items():print('  ',n,count[n],'first',v)
    (F.D/'report.json').write_text(json.dumps(dict(fields=k,first=first,count=count,info=info,sprites=sorted(seen),laser_pieces=segs),indent=1)+'\n')
