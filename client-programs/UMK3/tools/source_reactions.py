"""Normal, air and special reaction paths from MKREACT.C, verified in SCUS_94201.

Offline streams retain native 16.16 X velocity and Y displacement beside
legacy quantized reference rows. Corner callbacks use MKREACT hit/block
counters; the compositor alone scales elevation. AI followups, fatalities
and stage transitions remain separate.
"""
import struct
from source_combat import check_executable,script

HIT_TABLE=0x80096b88
BLOCK_TABLE=0x80096d20
KEEP_POSE=0x7fff
FLIGHT_FIELDS=128
# Kind 61, MK3 Smoke's spear (r_smoke_spear and the rope pull at
# 0x800690c0/0x800693dc): nine double_shaker pairs, the tug, then dizzy.
SPEAR_TUG=36
SPEAR_DIZZY=SPEAR_TUG+64


def descent_age(reaction):
    """First applied positive Y velocity in the initial native flight.

    The unused runtime animation-label byte carries this threshold instead;
    original animation numbers remain in the source/provenance JSON.
    """
    previous=0
    for age,(_,y) in enumerate(reaction['motion'][:reaction['landing']]):
        if y>previous:return age
        previous=y
    return 255


def verify(exe):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    expected={
        0x8006114c:0x0c00a246, # avoid_corner_trap calls bare fastxfer
        0x80061554:0x0c00a320, # ccp3 calls takeover_him_routine(TH_NORMAL)
        0x80028cbc:0x0c013bf6, # takeover_him stops the other object first
        0x80028d08:0x34630004, # takeover adds PM_REACTING (4)
        0x80028d10:0xa443047a, # writes flags before fastxfer
        0x80028d28:0x0c00a246, # takeover finally calls fastxfer
        0x8006155c:0x0c01899d, # ccp3 follows takeover with block_exit
        0x8006264c:0x0c018a01, # block_shake_n_exit calls block_shake first
        0x80062894:0x0c013bf6, # block_shake ends with stop_me
        0x80062654:0x0c01899d, # then block_exit, which does not stop again
        0x80062688:0x0c009ea9, # block_exit back_to_normal
        0x800626e8:0x34020015, # standing JI_JOY_BLOCK_LOOP
        0x800626f8:0x34020014, # short JI_JOY_DUCK_BLOCK_LOOP
        0x8004efe8:0xac80000c, # stop_me clears obj->oxvel immediately
        0x8004efec:0x0c013c01, # stop_me also calls set_x_vel(0)
        0x8004f01c:0xac259718, # set_x_vel stores p1 request, not obj->oxvel
        0x8004f040:0xac259720, # set_x_vel stores p2 request
        0x8004f044:0x03e00008, # then returns without writing the object
        0x8004fef4:0x8c250000, # low reaction byte indexes block_xfers
        0x8004ff54:0x24216b88, # high reaction byte indexes reaction_tables
        0x800600f0:0x34040002, # high kick: first picture 2
        0x80060100:0x34040006, # second picture 6
        0x8006010c:0x3402000a, # damping loop ten sleeps
        0x80060120:0x8e02000c, # high-kick damping reads actual obj->oxvel
        0x80060138:0x00023183, # vx >> 6
        0x80060f6c:0x34040003, # high punch animate speed 3
        0x80060f74:0x3405001c, # high punch animation HITHI
        0x80060b24:0x3406cccc, # elbow/knee velocity SCX(0x10000)
        0x80060b28:0x34040004, # elbow/knee animate speed 4
        0x800623c0:0x34040004, # uppercut block shake four cycles
        0x800623c8:0x34050002, # uppercut block sleep 2
        0x80062508:0x34040003, # common hard block cycles 3
        0x80062510:0x34050002, # common hard block sleep 2
        0x800641ac:0x34c69999, # punch block velocity 0x19999
        0x80060a40:0x34075199, # uppercut gravity SCY(0x6000)
        0x800612ec:0x34076ccc, # roundhouse gravity SCY(0x8000)
        0x80061ab8:0x34076ccc, # generic air hit gravity
        0x80061468:0x34040006, # HP hold corner counter
        0x80061470:0x34050004, # HP away counter
        0x8006148c:0x34040005, # LP hold counter
        0x80061494:0x34050003, # LP away counter
        0x80061538:0x34636666, # stumble velocity low half
        0x8006166c:0x34c69999, # grounded Ken velocity
        0x80061678:0x3402000a, # Ken initial ten sleeps
        0x800616cc:0x00063043, # Ken halve velocity
        0x800616c0:0x8e06000c, # Ken half reads actual object velocity
        0x800616e4:0x8e02000c, # loop test re-reads unchanged actual after setter
        0x800616fc:0x28421001, # stop halving threshold
        0x80061714:0x34040044, # wait_for_his_dog native height
        0x8002870c:0x2c840053, # CLOSE_TO_EDGE SCX(0x68)
    }
    for a,v in expected.items():assert word(a)==v,(hex(a),hex(word(a)),hex(v))
    hits=struct.unpack_from('<14I',exe,HIT_TABLE-base+2048)
    blocks=struct.unpack_from('<18I',exe,BLOCK_TABLE-base+2048)
    assert hits[:4]==(0x80060078,0x800601b4,0x80060f0c,0x80060fa0)
    assert blocks[17]==0x80064170
    return hits,blocks


def recipes(fighter):
    """Native hit IDs 0..9/12; internal 10=r_airpunch, 13=generic air hit.

    Kind 11 is unused. Kinds 14..31 encode native block IDs 0..17.
    Kinds 32..37 are zap/ball/square/slide/flying/flip-kick; 39 is air thaw. 58 is
    r_robo_tele, the victim of Sektor's teleport punch.
    59 is r_net, Cyrax's net; 60 r_robo_bomb, his bomb, which flies the victim
    toward him (negative away_x_vel). 61 is the spear: the victim lies in
    his first knockdown picture through nine (-2,+2) shakes of two fields
    each (held still here), is tugged in at SCX(0x60000+0x6666) until within 0x34 (the runtime
    leaves the tug there), then is dizzy for 64 fields at anirate 8.
    """
    result=[]
    for kind in range(62):
        for short in range(2):
            events=[];writes=[];animation=28;landing=getup=0
            def emit(pose,ticks,write=True):
                events.extend((pose,0) for _ in range(ticks))
                writes.extend([write]+[False]*(ticks-1))
            def animate(ani,rate,part=0,start=0):
                nonlocal animation
                animation=ani
                for pose,ticks,dx,flip in script(fighter,ani,part,rate)[start:]:
                    assert not dx and not flip,'Reaction root adjustments need explicit integration'
                    emit(pose,ticks)
            velocity=0;damping=False;flight=None;fixed_y=[];explicit_velocity=None
            if kind==61:
                down=script(fighter,30,0,1)[0][0]
                # The shaker's 2-pixel vertical jiggle is not kept: a
                # grounded flight would end at its first level field.
                emit(down,SPEAR_TUG+64)
                explicit_velocity=[0]*SPEAR_TUG+[-0x66666]*64
                dizzy=fighter.animation(37)
                for n in range(64):emit(dizzy[(n//8)%len(dizzy)],1,n%8==0)
                explicit_velocity+=[0]*64
                animation=37
            elif kind==59:
                # r_net: stumble part 2 at rate 4 under net_sleep; away_x_vel
                # loses SCX(0x2000) before each of 0x50 sleeps, then 0x20 still.
                frames=fighter.animation(32,part=1) # part 2 loops (ANI_JUMP)
                emit(KEEP_POSE,1,False) # net_sleep sleeps before next_anirate.
                for n in range(0x50+0x20-1):
                    emit(frames[(n//4)%len(frames)],1,n%4==0)
                explicit_velocity=[0x26666-0x1999*n for n in range(1,0x51)]+[0]*0x20
                animation=32
            elif kind==53:
                emit(script(fighter,32,0,1)[0][0],8)
                animate(32,4)
                explicit_velocity=[0x4cccc]*8+[0x33333]*(len(events)-8)
            elif kind==49:
                # ken_masters_xfer: ten sleeps, then a sleep before each
                # halving; wait_for_his_dog always adds one final sleep.
                velocity=0x59999;explicit_velocity=[velocity]*11
                while True:
                    velocity >>= 1;explicit_velocity.append(velocity)
                    # set_x_vel changes requested p*_xvel, not obj->oxvel.
                    # The loop condition sees the same old actual velocity
                    # as this assignment, so tests this new half, once.
                    if velocity<=0x1000:break
                emit(KEEP_POSE,len(explicit_velocity),False)
            elif kind in (50,57):
                if kind==57:emit(KEEP_POSE,128,False)
                animate(32,4);velocity=0x26666
                if kind==57:explicit_velocity=[0]*128+[velocity]*(len(events)-128)
            elif kind in (40,41):
                first=script(fighter,28,0,1)
                emit(first[3][0],3)
                animate(28,4);velocity=0 if kind==40 else 0x19999
            elif kind==0:
                first=script(fighter,28,0,1)
                emit(first[0][0],2);emit(first[1][0],16)
                animate(28,4,start=1);velocity=0x39999;damping=True
            elif kind in (1,3,5,6,7):
                ani=7 if short else 29
                animate(ani,4 if kind==1 else 3)
                velocity={1:0x33333,3:0,5:0x33333,6:0x39999,7:0x26666}[kind]
            elif kind in (2,9):
                animate(28,3 if kind==2 else 4)
                velocity=0 if kind==2 else 0xcccc
            elif kind==4:
                animate(31,5)
                animate(31,4,part=1)
                getup=len(events)
                animate(34,4)
                # gup2 uses next_anirate and sleeps 2 after displaying the
                # last image, instead of sleeping the full four fields.
                if events:events=events[:-2];writes=writes[:-2]
            elif kind in (8,10,12,13,33,34,35,36,37,39,42,43,44,45,46,47,51,52,54,56,58,60):
                # MKOBJ gravity_n_bounds adds gravity before display_object_lists
                # adds velocity. MKUTIL flight_call first sleeps, so the
                # contact field retains the pre-hit image.
                flight={8:(0x19999,-0xa3333,0x5199),
                        10:(0x26666,-0x51999,0x5f33),
                        12:(0x4cccc,-0x6cccc,0x6ccc),
                        13:(0x2cccc,-0x51999,0x6ccc),
                        33:(0x33333,-0x36666,0x3666),
                        34:(0x40000,-0x44000,0x6ccc),
                        35:(0x2cccc,-0x51999,0x5199),
                        36:(0x4cccc,-0x28ccc,0x3666),
                        37:(0x26666,-0x6cccc,0x6ccc),
                        39:(0,0xd999,0x6ccc),
                        42:(0x33333,-0x6cccc,0x6ccc),43:(0x19999,-0x6cccc,0x6ccc),
                        44:(0x80000,-0x6cccc,0x6ccc),45:(0x19999,-0xa3333,0x5199),
                        46:(0xcccc,-0xa3333,0x5199),47:(0x40000,-0x28ccc,0x6ccc),
                        51:(0x2cccc,-0x51999,0x6ccc),52:(0x2cccc,-0x51999,0x6ccc),54:(0x33333,-0x51999,0x8800),56:(0,0,0x6ccc),58:(0xcccc,-0x95999,0x5199),
                        60:(-0x26666,-0xa3333,0x5199)}[kind]
                vx,vy,g=flight;y=0
                frames=[p for p,_,_,_ in script(fighter,30,0,1)]
                for n in range(FLIGHT_FIELDS):
                    vy+=g;y+=vy
                    rate=4 if kind==35 else 5
                    pose=KEEP_POSE if n==0 else frames[min((n-1)//rate,len(frames)-1)]
                    events.append((pose,-(y*2//(3*65536))))
                    writes.append(n>0 and (n-1)%rate==0 and (n-1)//rate<len(frames))
                    fixed_y.append(y)
                landing=len(events)
                animate(30,4 if kind in (8,45,46,54,56,58,60) else 5 if kind==37 else 3,part=1)
                last=events[-1]
                emit(last[0],3 if kind in (8,45,46,54,56,58,60) else 4,False)
                getup=len(events)
                animate(33,4)
                events=events[:-2];writes=writes[:-2]
                velocity=vx
            elif kind==32:
                animate(32,4);velocity=0x33333
            elif 14<=kind<32 or kind==48:
                block=18 if kind==48 else kind-14
                if block not in (0,1,2,3,4,5,6,7,10,11,15,17,18):
                    result.append(None);continue
                ani=6 if short else 12
                frames=[p for p,_,_,_ in script(fighter,ani,0,1)]
                cycles=4 if block in (2,18) else 2 if block==3 else 3
                for _ in range(cycles):
                    emit(frames[1],3 if block==18 else 2);emit(frames[2],3 if block==18 else 2)
                velocity=0 if block in (0,3,5) else 0x33333 if block==2 else 0x3cccc if block==18 else 0x30000 if block in (7,15) else 0x19999
                animation=ani
            else:
                result.append(None);continue
            position=previous=0;stream=[];motion=[];vx=velocity
            for n,(pose,height) in enumerate(events):
                moving=not damping or n<18
                # The damping loop sleeps before changing velocity. Its
                # tenth decrement is immediately followed by stop_me.
                if damping and 9<=n<18:vx-=vx>>6
                step_v=explicit_velocity[n] if explicit_velocity else vx if moving and (not flight or n<landing) else 0
                position+=step_v
                q4=position//8192;dx=q4-previous;previous=q4
                stream.append((pose,dx,height))
                motion.append((step_v,fixed_y[n] if n<len(fixed_y) else 0))
            assert len(writes)==len(events)
            assert 0<len(stream)<256 and all(-128<=e[1]<=127 for e in stream)
            result.append(dict(kind=kind,short=short,animation=animation,landing=landing,getup=getup,
                length=len(stream),stream=stream,motion=motion,velocity=velocity,flight=flight,writes=writes))
    return result
