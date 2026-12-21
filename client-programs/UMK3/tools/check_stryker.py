"""Stryker's MKZAP grenades (bomb33, swat_bomb_proc) and stick sweep on AVR.

Commands enter through the shared input FIFO, as in check_cyrax. Each
grenade's height per field must follow the exported swat_bomb_proc path
(tools/source_grenade.py) and its x speed SCX(0x80000).
"""
import json,struct
from pathlib import Path
from native_fixture import Scene
OUT=Path(__file__).resolve().parents[1]/'build/actors'
STRYKER=7
LP,HP,LK,HK,DOWN,BLOCK=1,2,256,512,32,2048
OPPONENTS=(1,2,3,4,5,6,7,8)
GRENADE=17          # mk_projectile: shot kind 16
BURST=13            # shot kind 6+7: the lineup explosion


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);cases=[]
    keys=[0,0];paths=json.loads((OUT/'grenade.json').read_text())['paths']
    def val(n,p=0):return scene.raw(n,p+1)[p]
    def word(n,p=0):return struct.unpack('<2h',scene.raw(n,4))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(pad=None):
        run('mk_input_ready');scene.write('mk_input_raw',list(struct.pack('<2H',*(pad or keys))));run('mk_simulated')
    def root(p):return word('mk_x',p)*2+48+(val('position_fraction',p)>>3)
    def hits(p=0):return struct.unpack('<2H',scene.raw('mk_hits',4))[p]
    def blocks(p=1):return struct.unpack('<2H',scene.raw('mk_blocks',4))[p]
    def command(steps,p=0):
        for pad in steps:
            for _ in range(3):
                k=[0,0];k[p]=pad;k[1-p]=keys[1-p];field(k)
    def prepare(opponent,mirror,gap=100,guard=False):
        reset(STRYKER,mirror);scene.write('mk_fighter',[STRYKER,opponent]);scene.write('mk_roster',[STRYKER,opponent])
        scene.write('mk_x',[80+gap//2,80-gap//2] if mirror else [80-gap//2,80+gap//2])
        keys[:]=[0,BLOCK if guard else 0]
        for _ in range(4):field()
        return (64,128) if mirror else (128,64)

    # Down, Back + LP (low) or HP (high): bomb33 lobs a grenade at SCX(0x80000)
    # under SCY(0x6000) gravity; it bursts in the lineup explosion where it
    # strikes (r_swat_bomb), and the high one clears a near opponent.
    for opponent in OPPONENTS:
        for mirror in (False,True):
            for high,gap,strikes in ((False,80,True),(True,120,True),(True,60,False)):
                f,b=prepare(opponent,mirror,gap)
                command([DOWN,DOWN|b,b|(HP if high else LP),0])
                assert val('mk_action')==11 and val('mk_strike_kind')==int(high),(opponent,mirror,high,'grenade cast did not start',val('mk_action'),val('mk_strike_kind'))
                flight=[];burst=0;reaction=None
                for n in range(100):
                    field()
                    if val('mk_projectile')==GRENADE:flight.append((val('mk_projectile_age'),word('mk_projectile_x'),word('mk_projectile_y')))
                    elif flight and hits() and val('sky_break'):
                        burst+=1
                        if burst==2:reaction=val('mk_reaction',1)
                    elif flight:break
                assert len(flight)>=3,(opponent,mirror,high,'no grenade')
                for (a0,x0,y0),(a1,x1,y1) in zip(flight,flight[1:]):
                    assert a1==a0+1 and (x1-x0)*(-1 if mirror else 1) in (6,7),(opponent,mirror,high,'grenade x speed',a0,x1-x0)
                    assert y1-y0==paths[high][a1-1][0],(opponent,mirror,high,'grenade height',a1,y1-y0,paths[high][a1-1][0])
                if strikes:
                    assert hits()==1,(opponent,mirror,high,gap,'grenade missed')
                    assert reaction==33,(opponent,mirror,high,'not r_swat_bomb',reaction)
                    assert burst>=4,(opponent,mirror,high,'no lineup explosion',burst)
                else:
                    assert hits()==0 and val('mk_projectile')==0,(opponent,mirror,'high grenade struck a near opponent')
                    assert len(flight)<64,(opponent,mirror,'grenade stayed in play',len(flight))
                cases.append(dict(test='grenade',opponent=opponent,mirror=mirror,high=high,gap=gap,fields=len(flight),hit=hits(),burst=burst))
        print('Grenades passed against',opponent,flush=True)

    # Forward, Back + LP: the stick sweep slides in at SCX(0x60000) and trips
    # (r_stick_sweep); it must be blocked low, and a miss recovers slowly.
    for opponent in OPPONENTS:
        for mirror in (False,True):
            for gap,guard,outcome in ((30,False,'hit'),(60,False,'hit'),(30,True,'block'),(140,False,'miss')):
                f,b=prepare(opponent,mirror,gap,guard)
                if guard:keys[1]=BLOCK|DOWN
                start=root(0);command([f,b,b|LP,0])
                assert val('mk_action')==12,(opponent,mirror,gap,'stick sweep did not start',val('mk_action'))
                n=0
                while val('mk_action')==12 and n<90:field();n+=1
                slide=(root(0)-start)*(-1 if mirror else 1)
                if outcome=='hit':assert hits()==1 and val('mk_reaction',1)==5,(opponent,mirror,gap,'not tripped',hits(),val('mk_reaction',1))
                if outcome=='block':assert hits()==0 and blocks()==1,(opponent,mirror,'low block',hits(),blocks())
                if outcome=='miss':assert hits()==0 and blocks()==0,(opponent,mirror,'far sweep connected')
                assert slide>=20,(opponent,mirror,gap,'no slide',slide)
                assert (n>40)==(outcome!='hit'),(opponent,mirror,gap,outcome,'recovery',n)
                cases.append(dict(test='stick sweep',opponent=opponent,mirror=mirror,gap=gap,outcome=outcome,slide=slide,fields=n))
        print('Stick sweep passed against',opponent,flush=True)
    return dict(passed=True,cases=cases)
