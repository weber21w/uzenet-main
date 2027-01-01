"""Cyrax body-slam process/physics oracle, independent of exported motion rows."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from native_picture import asset_dir
from psx_assets import Disc,Fighter
from source_throws import frames
from source_cyrax_body import owner_program,VX,VY,GRAVITY


def exercise(api,symbols,reset,smoke=False):
    s=Scene(api,symbols);out=asset_dir();native=json.loads((out/'reactions.json').read_text())['fighters'];cases=[]
    names=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
    d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
    try:exe=d.get('MK3.EXE');fighters=[Fighter(d.get(f'{n}/{n}.BIN'),exe) for n in names]
    finally:d.file.close()
    owner=fighters[5]
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little')
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def y(p):return int.from_bytes(raw('mk_prop_y',4)[p*2:p*2+2],'little',signed=True)*65536+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    configurations=[(n,n&1,bool(n&2),n&1) for n in range(8)]
    configurations += [(5,p,mirror,first) for p in (0,1) for mirror in (False,True) for first in (0,1)]
    if smoke:configurations=[(0,0,False,0),(2,1,True,0)]
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for vi,p,mirror,first in configurations:
        reset(4,mirror);t=1-p;f=[4,4];f[t]=native[vi]['engine_slot']
        s.store('mk_fighter',f);s.store('mk_roster',f);s.store('mk_dispatch_first',[first]);s.store('mk_no_combos',[1]);s.store('mk_bomb',bytes(22))
        origin=(s.camera()>>16)+160;points=[0,0];points[p]=origin*65536+12345;points[t]=(origin+(-48 if mirror else 48))*65536+63001;s.place_roots(points);s.face_players()
        own_fraction=65535 if first==p else 11111;target_fraction=63001 if mirror else 0
        words('mk_jump_fraction',p,own_fraction);words('mk_jump_fraction',t,target_fraction)
        own=owner_program(owner,own_fraction);assert own['release']==43 and own['owner_end']==63
        paired,_=frames(fighters[vi],46,0);kdown=fighters[vi].animation(30,part=1)
        x=[s.q16(0),s.q16(1)];yy=[0,0];yy[p]=own_fraction;yy[t]=target_fraction
        requested=[0,0];actual=[0,0];target_vy=0;owner_vy=0;away=0;pending=False;released=None;flight_age=0;expected_pose=None;cursor=None;active=True;cleared=False
        getup=fighters[vi].animation(33)
        for age in range(119):
            if age==68:s.store('mk_no_repell',[255]) # Isolate bounce/getup after the verified impact hold.
            for actor in (first,1-first):
                if actor==p:
                    r=own['rows'][age] if age<len(own['rows']) else None
                    if r:x[p]+=(-1 if mirror else 1)*r['dx']*65536
                    if age==13:owner_vy=VY;away=-VX if x[t]>x[p] else VX
                    if 13<=age<43:
                        requested[t]=actual[t]=actual[p];target_vy=owner_vy
                        requested[p]=away
                        if r['write']:
                            k=(age-14)//4;vp,flip,(ox,oy)=paired[k]
                            face=(not mirror)^bool(flip)
                            x[t]=((x[p]>>16)+(-ox if face else ox))*65536+(x[t]&65535)
                            yy[t]=((yy[p]>>16)+fighters[vi].ground-owner.ground+oy)*65536+(yy[t]&65535)
                    elif age==43:
                        requested[p]=actual[p]=requested[t]=actual[t]=target_vy=0;pending=True
                    if age==57:yy[p]&=65535
                elif pending or (released is not None and active):
                    if pending:
                        pending=False;released=age;yy[t]&=65535;target_vy=-0x88000
                        requested[t]=0x26666 if x[p]>x[t] else -0x26666
                        flight_age=0;cursor=43
                    if cursor>43 and cursor<83 and yy[t]>>16>=0:cursor=83
                    if cursor>=115:
                        active=False;requested[t]=target_vy=0
                    elif cursor<83:
                        expected_pose=kdown[0 if not flight_age else min(1+(flight_age-1)//4,len(kdown)-1)]
                        target_vy+=0x6ccc;flight_age+=1
                    else:
                        yy[t]&=65535;requested[t]=target_vy=0
                        if cursor<93:expected_pose=kdown[min((cursor-83)//3,len(kdown)-1)]
                        else:
                            cleared=True;expected_pose=getup[min((cursor-93)//4,len(getup)-1)]
                    if active:cursor+=1
            # NativePhysics, then gravity_n_bounds, then object integration.
            x=s.no_repell_step(x,requested);actual=requested.copy()
            if 13<=age<43:owner_vy+=GRAVITY;yy[p]+=owner_vy
            if age>=13:yy[t]+=target_vy
            field(p,1 if age==0 else 0)
            assert (s.q16(p),y(p))==(x[p],yy[p]),(vi,p,mirror,first,age,'owner full16.16 position',s.q16(p),x[p],y(p),yy[p])
            assert (s.q16(t),y(t))==(x[t],yy[t]),(vi,p,mirror,first,age,'victim velocity copy/integer-only writes',s.q16(t),x[t],y(t),yy[t])
            assert val('mk_throw_tick')==min(age+1,63),(vi,p,mirror,first,age,'owner wake clock',val('mk_throw_tick'))
            if age<63:
                expected=native[5]['frames'].index(own['rows'][age]['pose'])
                actual_pose=word('mk_dispatch_pose',p)
                assert actual_pose==expected,(vi,p,mirror,first,age,'owner image sleep',actual_pose,expected)
            if released is not None:
                assert (word('mk_damage',t),val('mk_psx_fraction',t))==divmod(13*100+83,166),'UMK3 protected slam damage order'
                assert (val('mk_combo_hits',t),val('mk_combo_damage',t),val('mk_damage_scale',t))==((0,0,0) if cleared else (1,26,1)),('UMK3 explicit hit/raw-damage counters',age,p,first,val('mk_combo_hits',t),val('mk_combo_damage',t),val('mk_damage_scale',t))
                if active:
                    assert word('mk_dispatch_pose',t)==native[vi]['frames'].index(expected_pose),('released victim flight/land/getup image',age,p,first,cursor,word('mk_dispatch_pose',t),native[vi]['frames'].index(expected_pose))
                    assert not val('mk_reaction',t) and val('mk_action',t)==17,'body release did not own its victim process'
                else:assert not val('mk_action',t),'victim did not return after final getup sleep'
            if age==43:assert val('mk_no_repell')==63,'slam impact did not renew sans_repell'
        cases.append(dict(victim=native[vi]['engine_slot'],player=p,mirror=mirror,first=first,owner_fraction=own_fraction,victim_fraction=target_fraction,release_visit=released,fields=119,post_hold_no_repell_fixture_at=68))
        print('Native Cyrax body slam passed',cases[-1],flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'Cyrax body-slam stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
