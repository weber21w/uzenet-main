"""M_NOCOL belongs to the object across TH_SR, not its current action."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from source_sonya_bike import miss
from psx_assets import Disc,Fighter


def exercise(api,symbols,reset,body=False):
    out=Path(__file__).resolve().parents[1]/'build/actors';s=Scene(api,symbols);cases=[]
    disc=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
    sonya=Fighter(disc.get('SONYA/SONYA.BIN'),disc.get('MK3.EXE'));disc.file.close()
    trajectory=miss(sonya)
    catch_age=next(n for n,r in enumerate(trajectory['fields']) if r['no_collision'] and 3+sonya.ground-(r['post_y']>>16)>156)
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def knife(p,t):
        # Native knife rectangle is centered on the captured object's actual
        # multipart bounds; the shot is already free, independent of Kano.
        frame=word('mk_dispatch_pose',t);f=val('mk_dispatch_face',t)
        bounds=json.loads((out/'reactions.json').read_text())['fighters'][2]['bounds'][frame]
        l,top,r,bottom=bounds
        if f:l,r=-r,-l
        x=(s.q16(t)>>16)+48+(l+r)//2
        y=-sonya.ground+word('mk_prop_y',t,True)+(top+bottom)//2
        pair('mk_projectile',p,2);pair('mk_projectile_age',p,3);pair('mk_projectile_flip',p,0)
        words('mk_projectile_x',p,x-8);words('mk_projectile_y',p,y-1)
    for p in ((0,) if body else (0,1)):
      for mirror in (False,True):
       for owner_first in ((True,) if body else (False,True)):
        reset(1,mirror);t=1-p
        for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,3)
        s.store('mk_no_combos',[1]);s.store('mk_no_repell',[255]);s.store('mk_dispatch_first',[p if owner_first else t])
        points=[0,0];mid=(s.camera()>>16)+160
        points[p]=(mid+(-100 if mirror else 100))<<16;points[t]=(mid+(100 if mirror else -100))<<16
        s.place_roots(points);s.face_players()
        # Start Sonya's real command, then let her reach the native immune
        # ascent. Kano stays well clear until his airborne capture close.
        words('motion_history',t,0x112 if mirror else 0x332);pair('motion_age',t,33);pair('motion_total',t,0)
        s.store('mk_motion_third_age',[1,1]);field(t,512)
        assert val('mk_action',t)==12 and val('mk_strike_kind',t)==13,('bicycle fixture command failed',list(raw('mk_action')),list(raw('mk_strike_kind')),list(raw('motion_history',4)),list(raw('mk_button_mode')),list(raw('attack_facing')),list(raw('mk_motion_third_age')))
        for _ in range(catch_age):field()
        event=int.from_bytes(raw('prop_frame',32)[t*16+14:t*16+16],'little')
        assert event&0x2000,'fixture did not reach native bicycle immunity'
        # Catch from a nearby jump at the target's current integer height.
        run('mk_input_ready');height=word('mk_prop_y',t,True)
        pair('mk_native_jump',p,1);pair('mk_stance',p,4);pair('mk_native_y',p,height+117-sonya.ground-60)
        pair('mk_jump_fields',p,40);pair('mk_movement_step',p,0)
        points=[s.q16(i)+(48<<16) for i in (0,1)];points[p]=points[t]+(60 if mirror else -60)*65536
        s.place_roots(points);s.face_players();keys=[0,0];keys[p]=2048;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
        assert val('mk_throw_owner')==p+1 and val('mk_action',t)==17,('air slam did not capture the immune bicycle',height,list(raw('mk_action')),list(raw('mk_strike_kind')),list(raw('mk_native_y')),list(struct.unpack('<hh',raw('mk_prop_y',4))),list(raw('mk_button_mode')),list(raw('previous',4)),list(raw('mk_special_choice')),list(raw('mk_reaction')))
        hits=word('mk_hits',p);knife(p,t);field()
        assert word('mk_hits',p)==hits,('TH_SR lost target object M_NOCOL',p,mirror,owner_first)
        assert val('mk_projectile',p)==2,'immune captured victim consumed the older knife'
        pair('mk_projectile',p,0)
        assert val('native_power',t)&1,'capture did not retain the source object bit'
        # Neither independent air-slam fall performs reaction_start_chores.
        # The bit survives both flights and is cleared by gup2/back_to_normal.
        for age in range(100):
            field()
            boundary=raw('react_rule',16)[t*8+(5 if body else 6)]+(6 if body else 0)
            if val('mk_reaction',t) and val('mk_react_age',t)>=boundary:break
            assert val('native_power',t)&1,('air-slam flight cleared immunity before getup',age)
        else:raise AssertionError('captured target never reached getup')
        if body:
            assert val('native_power',t)&1,'grounded pre-getup target lost its source immunity'
            assert not val('mk_action',p),'thrower had not finished its air-slam recovery'
            # Isolate initialization from arena clearance and the preceding
            # bounce's long horizontal travel. Preserve the target process.
            points=[0,0];center=((s.camera()>>16)+160)<<16
            points[t]=center;points[p]=center+(38 if mirror else -38)*65536
            s.place_roots(points);s.face_players();field(p,1)
            assert val('mk_action',p)==10 and val('mk_action',t)==17,'ordinary throw refused grounded immune victim'
            assert not val('native_power',t),'body_slam_init did not run victim back_to_normal'
            cases.append(dict(test='ordinary body-slam initialization clears the grounded victim object immunity',mirror=mirror))
            continue
        assert not(val('native_power',t)&1),'gup2 did not clear immunity'
        hits=word('mk_hits',p);knife(p,t);field()
        assert word('mk_hits',p)==hits+1,'getup retained projectile immunity'
        pair('mk_projectile',p,0)
        cases.append(dict(test='native bicycle M_NOCOL survives air takeover and both falls until getup',player=p,mirror=mirror,owner_first=owner_first,catch_age=catch_age))
    return dict(passed=True,cases=cases)
