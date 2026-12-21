"""Cyrax's MKZAP net, MKPROP teleport and MKSLAM jumping slam on AVR.

Commands enter through the shared input FIFO, as in check_sektor.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene
OUT=Path(__file__).resolve().parents[1]/'build/actors'
CYRAX=4
LP,HP,LK,HK,DOWN,BLOCK=1,2,256,512,32,2048
OPPONENTS=(1,2,3,4,5,6,7,8)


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
    def command(steps,p=0):
        for pad in steps:
            for _ in range(3):
                k=[0,0];k[p]=pad;k[1-p]=keys[1-p];field(k)
    def prepare(opponent,mirror,gap=100,guard=False):
        reset(CYRAX,mirror);scene.write('mk_fighter',[CYRAX,opponent]);scene.write('mk_roster',[CYRAX,opponent])
        scene.write('mk_x',[80+gap//2,80-gap//2] if mirror else [80-gap//2,80+gap//2])
        keys[:]=[0,BLOCK if guard else 0]
        for _ in range(4):field()
        return (64,128) if mirror else (128,64)

    # Back, Back + LK: robo_open_chest, then the net flies at 0x4cccc.
    for opponent in OPPONENTS:
        for mirror in (False,True):
            f,b=prepare(opponent,mirror,200)
            command([b,0,b,b|LK,0])
            assert val('mk_action')==11,(opponent,mirror,'net cast did not start',val('mk_action'))
            seen=None
            for n in range(120):
                field()
                if val('mk_projectile')==15:
                    x=word('mk_projectile_x')
                    if seen is not None and val('mk_projectile_age')>2:
                        step=(x-seen)*(-1 if mirror else 1)
                        assert step in (4,5),(opponent,mirror,'net speed',step)
                    seen=x
                if hits():break
            assert hits()==1,(opponent,mirror,'net missed')
            # r_net: the victim stumbles away, then back toward him.
            field();assert val('mk_reaction',1)==60,(opponent,mirror,'not caught',val('mk_reaction',1))
            # STRKTBL 0x11 has zero damage; bar_reducer clamps it to one point.
            assert struct.unpack('<2H',scene.raw('mk_damage',4))[1]<=1,(opponent,mirror,'net damage',struct.unpack('<2H',scene.raw('mk_damage',4)))
            start=root(1);far=0
            for n in range(0x50+0x20):
                field();far=max(far,abs(root(1)-start))
            assert far>=20,(opponent,mirror,'netted victim did not stumble',far)
            cases.append(dict(test='net',opponent=opponent,mirror=mirror))
        print('Net passed against',opponent,flush=True)

    # Forward, Down + Block: explode, appear 67 behind him, reassemble.
    for opponent in OPPONENTS:
        for mirror in (False,True):
            f,b=prepare(opponent,mirror,100)
            command([f,DOWN,DOWN|BLOCK,0])
            assert val('mk_action')==12,(opponent,mirror,'teleport did not start',val('mk_action'))
            target=root(1);placed=False
            for n in range(80):
                field()
                if not placed and val('mk_action_tick')>=8:
                    placed=True
                    assert root(0)==target+(-67 if mirror else 67),(opponent,mirror,root(0),target)
                    assert val('attack_facing')==(0 if root(0)<root(1) else 1)
                if val('mk_action')==0:break
            assert placed and val('mk_action')==0,(opponent,mirror,'teleport did not finish')
            cases.append(dict(test='teleport',opponent=opponent,mirror=mirror))
        print('Teleport passed against',opponent,flush=True)
    # Hold LK, forward forward + HK (full) or back back + HK (mid): the bomb
    # falls, bounces twice, waits 0x40 fields and explodes once.
    bomb=json.loads((OUT/'bomb.json').read_text())
    for opponent in OPPONENTS:
        for mirror in (False,True):
            for full in (True,False):
                f,b=prepare(opponent,mirror,160)
                d=f if full else b
                # get_tsl(l_lk) must exceed 0x10 ticks (55 a second) at the HK close.
                for pad in [LK]*20+[LK|d]*3+[LK]*3+[LK|d]*3+[LK|d|HK]*2:field([pad,0])
                assert val('mk_action')==11 and val('mk_strike_kind')==(14 if full else 13),(opponent,mirror,full,'bomb cast did not start',val('mk_action'),val('mk_strike_kind'))
                gap=abs(root(0)-root(1));start=None;landed=None;clangs=[];events=word('audio_effects')
                for n in range(bomb['fields']+60):
                    field()
                    if val('mk_projectile')==16 and start is None:start=word('mk_projectile_x');seen_age=val('mk_projectile_age')
                    if val('mk_projectile')==16:landed=word('mk_projectile_x')
                    if word('audio_effects')!=events and val('audio_sfx_last') in (63,64):clangs.append((n,val('audio_sfx_last')))
                    events=word('audio_effects')
                    if hits():break
                assert start is not None,(opponent,mirror,full,'no bomb')
                travel=abs(landed-start)
                # get_bomb_vel speed, halved at each bounce (and for the mid bomb).
                scale=sum(1/2**(s&3) for _,s in bomb['rows'][seen_age:] if (s&3)<3)/32/(1 if full else 2)
                assert abs(travel-gap*scale)<=3,(opponent,mirror,full,travel,gap*scale)
                # bomb_gravity: clang 2, 1, 2 at each landing.
                assert [c for _,c in clangs]==[64,63,64],(opponent,mirror,full,'bomb clangs',clangs)
                if full:
                    assert hits()==1,(opponent,mirror,'full bomb missed',travel,gap)
                    field();assert val('mk_reaction',1)==61,(opponent,mirror,'not r_robo_bomb',val('mk_reaction',1))
                    # face_opponent then flip_multi: he flies facing away.
                    assert val('mk_dispatch_face',1)!=val('attack_facing',1),(opponent,mirror,'bomb victim faces Cyrax')
                cases.append(dict(test='bomb',opponent=opponent,mirror=mirror,full=full,gap=gap,travel=travel,hit=hits()))
        print('Bomb passed against',opponent,flush=True)

    # Forward + LP close: robo2_slam jumps away holding him, then throws.
    for opponent in OPPONENTS:
        for mirror in (False,True):
            f,b=prepare(opponent,mirror,20)
            start=root(0);command([f,f|LP])
            peak=0;heights=[]
            for _ in range(140):
                field();h=val('mk_jump_height');heights.append(h);peak=max(peak,h)
            assert hits()==1,(opponent,mirror,'slam throw')
            assert peak>=40,(opponent,mirror,'Cyrax did not jump',peak)
            assert heights[-1]==0,(opponent,mirror,'Cyrax did not land',heights[-8:])
            assert (root(0)<start)!=mirror,(opponent,mirror,'Cyrax jumps away',root(0),start)
            cases.append(dict(test='slam throw',opponent=opponent,mirror=mirror,peak=peak))
        print('Slam throw passed against',opponent,flush=True)
    return dict(passed=True,cases=cases)
