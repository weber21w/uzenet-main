"""Pad-driven paired throws on the linked AVR ROM, not a host simulation."""
import json,struct
from pathlib import Path
OUT=Path(__file__).resolve().parents[1]/'build/actors'
FIGHTERS=(1,2,3,5,6,4,7)


def exercise(api,symbols,reset,only=None,only_fighter=None):
    if only in ('phases','release'):
        from check_throw_phases import exercise as phases
        return phases(api,symbols,reset,release_only=only=='release',only_fighter=only_fighter)
    data=json.loads((OUT/'throws.json').read_text());cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=2):return scene.read(n,count)
    def val(n,p=0):return read(n)[p]
    def word(n,p=0):return int.from_bytes(read(n,4)[p*2:p*2+2],'little')
    def write(n,v):scene.write(n,v)
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
    def field():run('mk_simulated')
    def pad(p,k):api.command(f'SET_INPUT {p} {k} 2000')
    def pos(p):return scene.q4(p)
    def prepare(a,v,p,mirror):
        reset(a,mirror);fighters=[a,a];fighters[1-p]=v
        write('mk_fighter',fighters);write('mk_roster',fighters);write('mk_camera',[48])
        positions=[40,64] if not mirror else [64,40]
        if p:positions.reverse()
        write('mk_x',positions);write('position_fraction',[0,0])
        write('mk_throw_owner',[0]);write('mk_throw_tick',[0]);write('mk_guard_stun',[0,0])
    def start(p):
        pad(p,1)
        for _ in range(12):
            field()
            if val('mk_throw_owner')==p+1:break
        else:raise AssertionError(('Low Punch did not start throw',p,{n:list(read(n,2)) for n in ('mk_action','mk_stance','mk_native_jump','mk_guard_stun','mk_launch_height','mk_x','mk_fighter','mk_throw_owner','previous','mk_punch_pending')},list(read('mk_psx_buttons',4))))
        assert val('mk_throw_tick')==1
        pad(p,0)
    if only!='edges':
        from check_throw_phases import exercise as phases
        cases+=phases(api,symbols,reset,smoke=only=='smoke',only_fighter=only_fighter)['cases']
    if only=='smoke':return dict(passed=True,cases=cases)
    # Escape/range/air/landing/corner checks exercise actual button sampling.
    for label,setup,allowed in (
        ('standing Block does not escape',lambda:pad(1,2048),True),
        ('holding away escapes',lambda:(write('mk_x',[44,62]),pad(1,128)),False),
        ('outside native range',lambda:write('mk_x',[40,66]),False),
        ('airborne victim',lambda:(write('mk_action',[0,14]),write('mk_stun',[0,250]),write('mk_launch_height',[0,30])),False),
        ('human landing after allow_moves is throwable',lambda:(write('mk_native_jump',[0,1]),write('mk_jump_fields',[40,40]),write('mk_movement_step',[0,40])),True),
        ('wall behind thrower',lambda:scene.wall_clearance(False,60),False),
        ('frozen victim remains throwable',lambda:(write('mk_action',[0,14]),write('mk_stun',[0,250])),True)):
        prepare(1,2,0,False);setup()
        for _ in range(3):field()
        # Keep the human landing sleep active until LP is sampled. allow_moves
        # calls back_to_normal. Step41 means the landing visit already stopped Y
        # velocity; step40 still has the last descending velocity until visited.
        pad(0,1)
        for _ in range(8):
            if label.startswith('human landing'):write('mk_native_jump',[0,1]);write('mk_movement_step',[0,41])
            field()
            if val('mk_action'):break
        assert bool(val('mk_throw_owner'))==allowed,(label,val('mk_action'),val('mk_throw_owner'))
        if not allowed:assert val('mk_action')==1,'failed throw did not fall back to LP'
        cases.append(dict(test=label))
    # A victim's early getup must not shorten the independent owner recovery.
    for key in (16,32):
        prepare(3,1,0,False);start(0);r=data['fighters'][2][0]
        while val('mk_throw_tick')<r['getup']:field()
        pad(1,key)
        for _ in range(6):
            field()
            if val('mk_action',1)!=17:break
        assert val('mk_action',1)!=17
        assert val('mk_action')==10,'victim getup released owner early'
        for _ in range(r['owner_end']+2):
            if not val('mk_throw_owner'):break
            field()
        assert not val('mk_throw_owner'),'early-getup owner tracker did not finish'
        assert val('mk_action')==0
        cases.append(dict(test='independent getup and thrower recovery',key=key))
    prepare(1,3,0,False);start(0)
    while val('mk_throw_tick')<12:field()
    write('mk_action',[3,17]);field()
    assert not val('mk_throw_owner') and val('mk_action',1)==0 and val('mk_action')==3
    assert not val('mk_launch_height',1)
    cases.append(dict(test='interrupted owner releases held victim'))
    for wins in (0,1):
        prepare(1,3,0,False);write('mk_round_wins',[wins,0]);write('mk_damage',[0,0,99,0]);start(0)
        for _ in range(90):
            field()
            if word('mk_damage',1)>=100:break
        assert val('mk_round_state')==(5 if wins else 1) and val('mk_round_winner')==0
        if not wins:
            # A KO changes winner_status, not the victim's running process. It
            # completes the native fall, then gup2 -> check_stay_down waits
            # forever instead of showing a getup picture.
            rule=data['fighters'][0][2];floor=None
            for _ in range(rule['getup']+2):
                if val('mk_action',1)!=17:break
                assert val('mk_throw_victim_tick')<=rule['getup'],'defeated victim began its getup'
                floor=struct.unpack('<hh',read('mk_prop_y',4))[1];field()
            assert val('mk_action',1)!=17,'defeated victim stayed attached'
            assert floor is not None and val('mk_reaction',1)==55,'throw KO did not reach its floor reaction'
            down=word('mk_dispatch_pose',1)
            for _ in range(20):
                field();assert val('mk_reaction',1)==55 and word('mk_dispatch_pose',1)==down,'defeated victim got up'
        else:
            field();assert val('mk_action',1)!=17,(wins,'defeated victim stayed attached')
            # MKMAIN changes winner_status; the winner's throw process is
            # allowed to finish its native owner animation during Finish Him.
            for _ in range(data['fighters'][0][2]['owner_end']+1):
                if not val('mk_throw_owner'):break
                assert val('mk_action',1)!=17 and val('mk_throw_tick')<=data['fighters'][0][2]['owner_end']
                field()
        assert not val('mk_throw_owner'),(wins,'throw owner did not return',val('mk_throw_tick'))
        cases.append(dict(test='lethal throw enters normal round/finish flow',previous_wins=wins))
    # Check new paired artwork against the final composited pixels in SPI RAM.
    import numpy as np
    from PIL import Image
    graphics=json.loads((OUT/'psx.json').read_text())
    def unpack(raw,w,h):
        b=np.frombuffer(raw,np.uint8).reshape(h,w//2)
        return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
    for ai,a in enumerate(FIGHTERS):
        vi=(ai+1)%len(FIGHTERS);v=FIGHTERS[vi];mirror=bool(ai&1)
        prepare(a,v,0,mirror);start(0)
        r=data['fighters'][ai][vi]
        # Compare once the owner holds the victim: Sektor's arm swings at 12,
        # Cyrax and Stryker grab at 13 and 14.
        held=next(k for k,row in enumerate(r['stream']) if row[1]!=0xffff)
        while val('mk_throw_tick')<max(18 if ai in (1,4) else 10,held+2):field()
        age=scene.capture().val('mk_throw_tick')-1;row=r['stream'][age]
        assert age<r['release'] and row[0]!=0xffff and row[1]!=0xffff,(a,v,age,'throw drawn before both are posed')
        shown=read('mk_shown',9);expected=np.zeros((128,160),np.uint8)
        lift=0
        if a==4 and 12<age<r['release']: # Cyrax's slam jump (throws.inc CyraxSlamJump) lifts the drawn owner.
            n=age-12;lift=max(0,int(-((n*-0x146666+n*(n+1)//2*0x161ec)>>16)*2/3))
        order=((0,ai),(1,vi)) if row[4]&4 else ((1,vi),(0,ai))
        for p,slot in order:
            id=row[p]&0x7fff;face=int(mirror)^(row[p]>>15)
            offset,w,left,h,top=struct.unpack('<IBbBb',api.memory('SPIRAM',graphics['fighters'][slot]['directory']+id*8,8))
            pixels=unpack(api.memory('SPIRAM',offset,(w//2)*h),w,h) # One stored orientation; the renderer mirrors it.
            if face:pixels=pixels[:,::-1]
            dx=shown[1+p]+(48-w-left if face else left)
            dy=38+top+(int(row[3]*2/3) if p else -lift)
            for yy in range(h):
                sy=dy+yy
                if sy<15 or sy>=126:continue
                lo=max(0,dx);hi=min(160,dx+w)
                if hi<=lo:continue
                src=pixels[yy,lo-dx:hi-dx];dst=expected[sy,lo:hi];dst[src!=0]=src[src!=0]
        actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
        mask=expected!=0
        assert mask.sum()>200 and np.array_equal(actual[mask],expected[mask]),(a,v,age,'paired sprite pixels',np.count_nonzero(actual[mask]!=expected[mask]))
        palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
        rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
        Image.fromarray(rgb[actual]).resize((640,512),Image.Resampling.NEAREST).save(OUT/f'throw-{a}.png')
        cases.append(dict(attacker=a,victim=v,facing=int(mirror),test='paired sprite pixel comparison',pixels=int(mask.sum())))
    return dict(passed=True,cases=cases)
