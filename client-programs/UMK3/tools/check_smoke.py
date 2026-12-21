"""Smoke's spear (MK3 do_zap 0x1e and the rope pull), teleport punch,
invisibility and throw on AVR.

Commands enter through the shared input FIFO, as in check_stryker. The spear
flies at SCX(0x80000); on contact the victim is shaken, tugged in to within
0x34 and left dizzy (reaction 61, tools/source_reactions.py).
"""
import struct
from native_fixture import Scene
SMOKE=8
LP,HP,LK,UP,DOWN,RUN,BLOCK=1,2,256,16,32,1024,2048
OPPONENTS=(1,2,3,4,5,6,7,8)
ROPE=18             # mk_projectile: shot kind 17
SPEAR_REACTION=62   # mk_reaction is kind+1


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);cases=[]
    keys=[0,0]
    def val(n,p=0):return scene.raw(n,p+1)[p]
    def word(n,p=0):return struct.unpack('<2h',scene.raw(n,4))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(pad=None):
        run('mk_input_ready');scene.write('mk_input_raw',list(struct.pack('<2H',*(pad or keys))));run('mk_simulated')
    def root(p):return word('mk_x',p)*2+48+(val('position_fraction',p)>>3)
    def hits(p=0):return struct.unpack('<2H',scene.raw('mk_hits',4))[p]
    def blocks(p=1):return struct.unpack('<2H',scene.raw('mk_blocks',4))[p]
    def command(steps,p=0,hold=0):
        for pad in steps:
            for _ in range(3):
                k=[0,0];k[p]=pad|hold;k[1-p]=keys[1-p];field(k)
    def prepare(opponent,mirror,gap=100,guard=False):
        reset(SMOKE,mirror);scene.write('mk_fighter',[SMOKE,opponent]);scene.write('mk_roster',[SMOKE,opponent])
        scene.write('mk_x',[80+gap//2,80-gap//2] if mirror else [80-gap//2,80+gap//2])
        keys[:]=[0,BLOCK if guard else 0]
        for _ in range(4):field()
        return (64,128) if mirror else (128,64)

    # Back, Back + LP: the spear strikes, the rope pulls him in, he is dizzy.
    for opponent in OPPONENTS:
        for mirror in (False,True):
            for gap,guard in ((160,False),(100,False),(160,True)):
                f,b=prepare(opponent,mirror,gap,guard)
                command([b,0,b,b|LP,0])
                assert val('mk_action')==11 and val('mk_strike_kind')==0,(opponent,mirror,'spear did not start',val('mk_action'))
                flight=[];pulled=dizzy=0;start=abs(root(1)-root(0));closest=start
                for n in range(260):
                    field()
                    if val('mk_projectile')==ROPE and not val('mk_reaction',1):flight.append(word('mk_projectile_x'))
                    if val('mk_reaction',1)==SPEAR_REACTION:
                        pulled+=1;closest=min(closest,abs(root(1)-root(0)))
                        if val('mk_react_age',1)>=100:dizzy+=1
                    elif pulled:break
                assert len(flight)>=2,(opponent,mirror,gap,'no spear flight')
                for x0,x1 in zip(flight,flight[1:]):
                    assert (x1-x0)*(-1 if mirror else 1)==8,(opponent,mirror,gap,'spear speed',x1-x0)
                if guard:
                    assert hits()==0 and blocks()>=1 and not pulled,(opponent,mirror,'blocked spear',hits(),blocks(),pulled)
                else:
                    assert hits()==1 and pulled,(opponent,mirror,gap,'spear missed',hits(),pulled)
                    assert closest<=0x34+8,(opponent,mirror,gap,'not pulled in',start,closest)
                    assert dizzy>=60,(opponent,mirror,gap,'not dizzy',dizzy)
                    assert val('mk_projectile')!=ROPE,(opponent,mirror,'rope left behind')
                cases.append(dict(test='spear',opponent=opponent,mirror=mirror,gap=gap,guard=guard,flight=len(flight),pulled=pulled,closest=closest))
        print('Spear passed against',opponent,flush=True)

    # Forward, Forward + LK: Sektor's robo teleport punch, shared.
    for opponent in (1,2,5):
        for mirror in (False,True):
            for blocked in (False,True):
                f,b=prepare(opponent,mirror,100,blocked)
                command([f,0,f,f|LK,0])
                assert val('mk_action')==12,(opponent,mirror,'teleport did not start')
                for n in range(140):
                    field()
                    if val('mk_action')==0 and n>20:break
                if blocked:assert hits()==0 and blocks()>=1,(opponent,mirror,'blocked teleport')
                else:assert hits()==1,(opponent,mirror,'teleport punch missed')
                cases.append(dict(test='teleport punch',opponent=opponent,mirror=mirror,blocked=blocked))
        print('Teleport passed against',opponent,flush=True)

    # Block, Up, Up + Run: stat_do_inviso hides him until he does it again;
    # he still fights, and shows while reacting to a hit.
    for mirror in (False,True):
        f,b=prepare(2,mirror,120)
        command([UP,0,UP,UP|RUN,0],hold=BLOCK)
        assert val('mk_action')==12 and val('mk_strike_kind')==12,(mirror,'invisibility did not start',val('mk_action'),val('mk_strike_kind'))
        for _ in range(40):field()
        assert val('mk_action')==0 and val('mk_invisible')&1,(mirror,'not invisible',val('mk_action'),val('mk_invisible'))
        drawn=scene.capture()
        assert val('draw_height')==0,(mirror,'invisible Smoke drawn')
        command([f,0,f,f|LK,0])
        for _ in range(140):
            field()
            if val('mk_action')==0:break
        assert hits()==1 and val('mk_invisible')&1,(mirror,'invisible teleport punch')
        for _ in range(60):field()
        command([UP,0,UP,UP|RUN,0],hold=BLOCK)
        for _ in range(40):field()
        assert not val('mk_invisible')&1,(mirror,'did not reappear')
        scene.capture()
        assert val('draw_height'),(mirror,'visible Smoke not drawn')
        cases.append(dict(test='invisibility',mirror=mirror))
    print('Invisibility passed',flush=True)

    # Forward + LP close: smoke_slam.
    for opponent in OPPONENTS:
        for mirror in (False,True):
            f,b=prepare(opponent,mirror,20)
            command([f,f|LP])
            for _ in range(140):field()
            assert hits()==1,(opponent,mirror,'throw')
            cases.append(dict(test='throw',opponent=opponent,mirror=mirror))
    print('Throw passed',flush=True)
    return dict(passed=True,cases=len(cases))
