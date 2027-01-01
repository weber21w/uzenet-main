"""Sektor's MKZAP rockets, MKPROP teleport punch and MKSLAM arm throw on AVR.

Commands enter through the shared input FIFO, as in check_impacts. Rocket
velocities are compared each field with the integer model in source_rockets;
flight pictures are compared with the exported art.
"""
import json,struct
from pathlib import Path
from native_picture import asset_dir
import numpy as np
from native_fixture import Scene
from check_combo_message import screen,save
from source_rockets import straight,hunt,direction
OUT=asset_dir()
SEKTOR=6
LP,HP,LK,DOWN=1,2,256,32


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);cases=[]
    meta=json.loads((OUT/'specials.json').read_text());bank=(OUT/'MK.DAT').read_bytes()
    record=next(q for q in meta['projectiles'] if q['engine_slot']==SEKTOR)
    ground={r['engine_slot']:r['ground'] for r in json.loads((OUT/'reactions.json').read_text())['fighters']}
    keys=[0,0]
    # Paint the free stack: rocket_hunt's 32-bit divides run inside the field.
    # Only below the boot high-water mark: the paused frames above it are live.
    end=symbols['__bss_end']&4095;below=api.memory('SRAM',end,150)
    depth=next((n for n,b in enumerate(below) if b),150);api.command(f'WRITE_MEM SRAM {end} '+' '.join(['165']*depth))
    def val(n,p=0):return scene.raw(n,p+1)[p]
    def word(n,p=0):return struct.unpack('<2h',scene.raw(n,4))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(pad=None):
        run('mk_input_ready');scene.write('mk_input_raw',list(struct.pack('<2H',*(pad or keys))));run('mk_simulated')
    def rocket(p=0):
        x,y,picture,age,death=struct.unpack('<iiHBB',scene.raw('mk_clone',24)[p*12:p*12+12])
        return x,y,death
    def root(p):return word('mk_x',p)*2+48+(val('position_fraction',p)>>3)
    def command(steps,p=0):
        for pad in steps:
            for _ in range(3):
                k=[0,0];k[p]=pad;k[1-p]=keys[1-p];field(k)
    def prepare(opponent,mirror,gap=100,guard=False):
        reset(SEKTOR,mirror);scene.write('mk_fighter',[SEKTOR,opponent]);scene.write('mk_roster',[SEKTOR,opponent])
        scene.write('mk_x',[80+gap//2,80-gap//2] if mirror else [80-gap//2,80+gap//2])
        keys[:]=[0,2048 if guard else 0]
        for _ in range(4):field()
        return (64,128) if mirror else (128,64)
    def rocket_pixels(drawn,p=0):
        x,y,picture,age,death=struct.unpack('<iiHBB',drawn.raw('mk_clone',24)[p*12:p*12+12])
        rage=drawn.val('mk_projectile_age',p)
        if drawn.val('mk_projectile',p)!=7:return 0
        part=direction(x,y);phase=part*2+(((rage//3) if death else rage)&1)
        q=record['pictures'][phase];w,h=q['width'],q['height'];face=drawn.val('mk_projectile_flip',p)
        art=np.frombuffer(bank[q['offset']:][:w*h//2],np.uint8).reshape(h,w//2)
        art=np.stack((art>>4,art&15),axis=-1).reshape(h,w)
        if face:art=art[:,::-1]
        dx,dy=record['root_values'][phase]
        if face:dx=-dx-w*2
        left=((drawn.signed('mk_projectile_x',p)-(drawn.camera()>>16)+dx)//2)&~1
        top=114+int(drawn.signed('mk_projectile_y',p)*2/3)+dy
        actual=screen(scene);drew=bad=0
        for yy in range(h):
            for xx in range(w):
                if art[yy,xx] and 15<=top+yy<126 and 0<=left+xx<160:drew+=1;bad+=int(actual[top+yy,left+xx]!=art[yy,xx])
        assert bad<=drew*.1,('rocket pixels',phase,bad,drew)
        return drew

    # Forward, Forward + LP: the straight rocket speeds up a sixteenth a wake.
    for opponent in (1,2,3,5,6,4,7,8):
        for mirror in (False,True):
            f,b=prepare(opponent,mirror)
            command([f,0,f,f|LP,0]);seen=[];pixels=0;vx=None
            for n in range(80):
                if n%4==3:
                    drawn=scene.capture();pixels+=rocket_pixels(drawn)
                else:field()
                if val('mk_projectile')!=7:
                    if seen:break
                    continue
                v,vy,death=rocket();age=val('mk_projectile_age');assert death==0 and vy==0
                if vx is not None and age>=2:
                    assert v==straight(vx) or n%4==3,(opponent,mirror,age,v,vx)
                if vx is None:assert abs(v)==0x33333 and (v<0)==mirror,(v,mirror)
                vx=v;seen.append(age)
            hits=struct.unpack('<2H',scene.raw('mk_hits',4))
            assert hits[0]==1 and val('mk_reaction',1)==33,(opponent,mirror,'straight rocket missed',hits,val('mk_reaction',1))
            assert pixels or opponent!=2,'no rocket pictures compared'
            for _ in range(6):field()
            assert val('sky_break')==0 or val('sky_break')>1,'rocket explosion'
            cases.append(dict(test='straight rocket',opponent=opponent,mirror=mirror,wakes=len(seen),pixels=pixels))
        print('Straight rocket passed against',opponent,flush=True)

    # Forward, Down, Back + HP: rocket_hunt steers toward the chest.
    for opponent in (2,5):
        for mirror in (False,True):
            f,b=prepare(opponent,mirror,140)
            command([f,DOWN,b,b|HP,0]);last=None;hunted=0;pixels=0
            for n in range(240):
                if n%5==4:drawn=scene.capture();pixels+=rocket_pixels(drawn)
                else:field()
                if val('mk_projectile')!=7:
                    if last:break
                    continue
                vx,vy,death=rocket();age=val('mk_projectile_age')
                x,y=word('mk_projectile_x'),word('mk_projectile_y')
                if last and n%5!=4 and death==1:
                    (px,py,pvx,pvy,page)=last
                    if age>=26:
                        expected=hunt(px,py,pvx,pvy,root(1),-ground[opponent])
                        assert expected and (vx,vy)==expected,(opponent,mirror,age,(vx,vy),expected)
                        hunted+=1
                    elif age>=10 and age<25:assert vy==pvy-0x8800
                    else:assert vy==pvy
                if not death:raise AssertionError('homing rocket lost its flag')
                last=(x,y,vx,vy,age)
            assert hunted>4 and val('mk_hits')==1,(opponent,mirror,'homing rocket',hunted,list(scene.raw('mk_hits',4)))
            assert pixels,'no homing rocket pictures compared'
            cases.append(dict(test='homing rocket',opponent=opponent,mirror=mirror,hunting_wakes=hunted,pixels=pixels))
        print('Homing rocket passed against',opponent,flush=True)

    # One rocket at a time: a second command while one flies is refused.
    f,b=prepare(2,False,240)
    command([f,DOWN,b,b|HP,0])
    while val('mk_action'):field()
    assert val('mk_projectile')==7
    command([f,0,f,f|LP,0]);assert val('mk_action')!=11 and val('mk_projectile')==7,'second rocket accepted'
    cases.append(dict(test='one rocket at a time'))

    # Forward, Forward + LK: fall through the floor, rise 51 behind and punch.
    for opponent in (1,2,3,5,6,4,7,8):
        for mirror in (False,True):
            for blocked in (False,True):
                f,b=prepare(opponent,mirror,100,blocked)
                command([f,0,f,f|LK,0])
                assert val('mk_action')==12,'teleport did not start'
                before=root(1);moved=None;top=0
                for n in range(120):
                    field()
                    if moved is None and val('mk_skill_step')==1:
                        moved=root(0);facing=val('attack_facing')
                        # 51 behind a standing opponent, who faces Sektor's start.
                        assert root(0)==before+(-51 if mirror else 51),(opponent,mirror,root(0),before)
                        assert facing==(0 if root(0)<root(1) else 1)
                    if val('mk_skill_step')==1:top=min(top,word('mk_prop_y'))
                    if val('mk_action')==0 and moved is not None:break
                hits=struct.unpack('<2H',scene.raw('mk_hits',4))
                if blocked:assert hits[0]==0 and struct.unpack('<2H',scene.raw('mk_blocks',4))[1]>=1
                else:
                    assert hits[0]==1,(opponent,mirror,'teleport punch missed')
                    assert val('mk_stamina')==0,'robo_tele hit keeps the attacker run bar'
                cases.append(dict(test='teleport punch',opponent=opponent,mirror=mirror,blocked=blocked,peak=top))
        print('Teleport passed against',opponent,flush=True)

    # Forward + LP close: the arm throw carries the victim over his head.
    for opponent in (1,2,3,5,6,4,7,8):
        for mirror in (False,True):
            f,b=prepare(opponent,mirror,20)
            start=root(0);command([f,f|LP])
            for _ in range(140):field()
            assert struct.unpack('<2H',scene.raw('mk_hits',4))[0]==1,(opponent,mirror,'arm throw')
            assert (root(1)<start)!=mirror,'the throw lands behind him'
            cases.append(dict(test='arm throw',opponent=opponent,mirror=mirror))
        print('Arm throw passed against',opponent,flush=True)
    assert val('walk_missed')==0
    painted=api.memory('SRAM',end,depth);free=next((n for n,b in enumerate(painted) if b!=165),depth)
    print('Lowest free stack',free,'bytes',flush=True);assert free>=16
    return dict(passed=True,cases=cases,free_stack_bytes=free)
