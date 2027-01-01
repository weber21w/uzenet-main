"""A bicycle wake fully matches roots; air-throw ANI_OFFSET_XY does not."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene
from source_geometry import strike_geometry


def exercise(api,symbols,reset):
    out=asset_dir();s=Scene(api,symbols);cases=[];writes=[]
    from psx_assets import Disc,Fighter
    from source_sonya_bike import capture
    d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE')
    sonya=Fighter(d.get('SONYA/SONYA.BIN'),exe);kano=Fighter(d.get('KANO/KANO.BIN'),exe);d.file.close()
    fighters=json.loads((out/'reactions.json').read_text())['fighters']
    rule=json.loads((out/'extended.json').read_text())['fighters'][2]['strikes'][5]
    left,right,top,width,height,*_=strike_geometry(rule['box'],rule['flags'],0,0)
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def y(p):return (word('mk_prop_y',p,True)<<16)+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    for p in (0,1):
      for mirror in (False,True):
       for first in (p,1-p):
        reset(3,mirror);t=1-p
        for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,1)
        s.store('mk_dispatch_first',[first]);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1])
        points=[0,0];points[p]=((s.camera()>>16)+(220 if mirror else 100))*65536+12345;points[t]=points[p]+(-180 if mirror else 180)*65536
        s.place_roots(points);s.face_players();words('mk_jump_fraction',p,54321)
        words('motion_history',p,0x112 if mirror else 0x332);pair('motion_age',p,33);pair('motion_total',p,0);pair('mk_motion_third_age',p,2)
        field(p,512);assert val('mk_action',p)==12 and val('mk_strike_kind',p)==13,'bicycle command failed'
        for _ in range(6):field()
        points=[s.q16(q)+(48<<16) for q in (0,1)];points[t]=points[p]+(-38 if mirror else 38)*65536;s.place_roots(points)
        field();assert val('mk_throw_owner')==p+1 and val('mk_action',t)==17,'bicycle capture failed'
        l,u,r,b=fighters[0]['bounds'][word('mk_dispatch_pose',t)]
        if val('mk_dispatch_face',t):l,r=-r,-l
        cx=(s.q16(t)>>16)+48+(l+r)//2;cy=-fighters[0]['ground']+word('mk_prop_y',t,True)+(u+b)//2
        pair('mk_projectile',p,4);pair('mk_projectile_age',p,3);pair('mk_projectile_flip',p,mirror)
        words('mk_projectile_x',p,cx-(right if mirror else left)-width//2);words('mk_projectile_y',p,cy-top-height//2)
        hits=word('mk_hits',p);field()
        assert word('mk_hits',p)==hits+1,'older ring did not collide'
        assert val('mk_reaction',t)==14 or val('mk_react_pending',t)==14,'ring did not transfer captured victim'
        different=False
        for age in (2,3):
            run('mk_input_ready');s.store('mk_input_raw',[0,0,0,0]);run('PairedForce')
            before=y(t);origin=int.from_bytes(raw('react_origin',8)[t*4:t*4+4],'little',signed=True)
            expected_x=s.q16(p)+(-38 if mirror else 38)*65536
            expected_y=y(p)+(fighters[0]['ground']-fighters[2]['ground']-27)*65536
            different|=(before&65535)!=(expected_y&65535)
            api.command('STEP_OUT');api.wait()
            actual_origin=int.from_bytes(raw('react_origin',8)[t*4:t*4+4],'little',signed=True)
            assert s.q16(t)==expected_x and y(t)==expected_y,('bicycle stopped copying full roots',p,mirror,first,age,s.q16(t),expected_x,y(t),expected_y)
            assert actual_origin==origin+expected_y-before,'bicycle did not rebase independent flight'
            writes.append(dict(player=p,mirror=mirror,first=first,age=age,x=expected_x,y=expected_y))
            run('mk_simulated')
            assert y(t)==y(p)+(fighters[0]['ground']-fighters[2]['ground']-27)*65536,('bike_hit_call did not copy owner vertical velocity/gravity',p,mirror,first,age,y(t),y(p))
        assert different or first!=p,'fixture did not distinguish full root match from integer offset'
        release=capture(sonya,kano,7,54321,flipped=mirror,owner_first=first==p)['release_wake']
        for age in range(4,release):
            field()
            assert y(t)==y(p)+(fighters[0]['ground']-fighters[2]['ground']-27)*65536,('bicycle vertical copy failed through ascent/descent',p,mirror,first,age,y(t),y(p))
        cases.append(dict(test='bike_hit_call full-root and vertical copies through ascent/descent after independent ring reaction',player=p,mirror=mirror,first=first,release=release))
    return dict(passed=True,cases=cases,offset_writes=writes)
