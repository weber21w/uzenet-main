"""Source damage ordering and freeze object motion on the linked AVR game."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from source_damage_freeze import damage_points,block_survives,display_damage,freeze_offset,FREEZE_FIELDS
from source_geometry import strike_geometry,world_hurt


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols)
    combat=json.loads((out/'combat.json').read_text());reactions=json.loads((out/'reactions.json').read_text());ext=json.loads((out/'extended.json').read_text())
    desired=[0,0];cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):
        b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');scene.write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def setup(f,p=0,mirror=False):
        desired[:]=[0,0];reset(f,mirror);t=1-p
        layout=[0,0];layout[p]=64 if mirror else 40;layout[t]=40 if mirror else 64
        scene.write('mk_x',layout);scene.face_players();scene.write('mk_dispatch_first',[p]);scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);return t
    def health(p,strength):
        d,f=display_damage(166-strength);words('mk_damage',p,d);pair('mk_psx_fraction',p,f)
    def guard(p):
        desired[p]=2048;pair('mk_stance',p,2);pair('mk_movement_step',p,9);pair('mk_movement_done',p,2);pair('mk_button_mode',p,0)
    def normal(kind,strength,protected,p,mirror):
        t=setup(1,p,mirror);r=combat['fighters'][0]['normals'][kind];health(t,strength);guard(t);pair('mk_damage_scale',t,2 if protected else 0)
        pair('mk_action',p,5 if kind==4 else 7 if kind==7 else 2);pair('mk_strike_kind',p,kind);pair('mk_action_tick',p,r['startup_ticks']);pair('mk_button_mode',p,0)
        field();blocked=block_survives(strength,r['chip']);points=damage_points(r['chip'] if blocked else r['damage'],protected)
        assert word('mk_blocks',t)==int(blocked) and word('mk_hits',p)==int(not blocked),(kind,strength,protected,p,'raw chip guard threshold')
        d,f=display_damage(166-strength+points)
        assert (word('mk_damage',t),val('mk_psx_fraction',t))==(d,f),(kind,strength,protected,'native minimum/conversion',word('mk_damage',t),val('mk_psx_fraction',t),(d,f))
        assert val('mk_skill_step',p)==2,'source f_block was lost after an ineffective guard'
        cases.append(dict(test='raw chip threshold, protection then minimum, attacker retains f_block',kind=kind,strength=strength,protected=protected,player=p,mirror=mirror,blocked=blocked,points=points))
    guard_address=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard_address} '+' '.join(['165']*16))
    for kind in (2,4,7):
        chip=combat['fighters'][0]['normals'][kind]['chip']
        for strength,protected in ((166,False),(166,True),(chip+1,True),(chip,True),(max(1,chip-1),True)):
            for p,mirror in ((0,False),(1,True)):normal(kind,strength,protected,p,mirror)
    print('Native minimum damage and raw chip guard thresholds passed',flush=True)
    def ice(p=0,mirror=False,strength=166,blocked=False,protected=False,air=0,fraction=0,wall=None):
        t=setup(2,p,mirror);health(t,strength);pair('mk_damage_scale',t,2 if protected else 0)
        cam=scene.camera()>>16
        if wall:
            limits=scene.limits();scene.set_camera(limits[wall]<<16);cam=scene.camera()>>16
            target=limits['player_left' if wall=='left' else 'player_right']
            owner=target+(80 if mirror else -80)
        else:owner=cam+(220 if mirror else 100);target=cam+(140 if mirror else 180)
        points=[0,0];points[p]=owner<<16;points[t]=(target<<16)+fraction;scene.place_roots(points);scene.face_players()
        pair('mk_launch_height',t,air);words('mk_jump_fraction',t,60001 if air else 0)
        if blocked:guard(t)
        strike=ext['fighters'][1]['strikes'][5];a,b,_,w,*_=strike_geometry(strike['box'],strike['flags'],0,0)
        shot=target-(b if mirror else a)-w//2
        pair('mk_projectile',p,3);pair('mk_projectile_age',p,10);pair('mk_projectile_flip',p,int(mirror));words('mk_projectile_x',p,shot);words('mk_projectile_y',p,(-115+47)&65535)
        before=scene.q16(t);field()
        assert word('mk_blocks',t)==int(blocked) and word('mk_hits',p)==int(not blocked),'ice did not take intended contact branch'
        assert (word('mk_damage',t),val('mk_psx_fraction',t))==display_damage(167-strength),'zero raw ice damage did not take one native point'
        assert not any(raw('mk_blood_age')),'minimum ice damage incorrectly emitted blood'
        return t,before
    for p,mirror in ((0,False),(1,True)):
        for strength in (166,1):
            for blocked in (False,True):
                for protected in (False,True):
                    t,_=ice(p,mirror,strength,blocked,protected)
                    if strength==1:assert val('mk_round_state')==1 and val('mk_round_winner')==p,'one-point ice did not resolve lethal hit/chip'
                    elif not blocked:assert val('mk_action',t)==14 and val('mk_no_block',t)==1
                    cases.append(dict(test='zero raw ice hit/chip still takes one point, including lethal blocked ice',player=p,mirror=mirror,strength=strength,blocked=blocked,protected=protected))
    print('Native zero-damage ice minimum, blocked lethal ice and blood suppression passed',flush=True)
    for p,mirror,air,fraction,wall in ((0,False,0,0,None),(0,True,0,60001,None),(1,False,40,12345,None),(1,True,40,60001,None),(0,True,0,30001,'left'),(1,False,0,50001,'right')):
        t,start=ice(p,mirror,air=air,fraction=fraction,wall=wall,protected=True)
        pose=word('frozen_pose',t);facing=val('attack_facing',t);expected=scene.integrate(start+freeze_offset(0)*65536,0)
        pair('mk_combo_hits',t,2);pair('mk_react_blocks',t,3)
        assert scene.q16(t)==expected
        for age in range(1,FREEZE_FIELDS):
            field();expected=scene.integrate(expected+(freeze_offset(age)-freeze_offset(age-1))*65536,0)
            assert scene.q16(t)==expected,(p,mirror,air,age,wall,'native integer shake/subpixels',scene.q16(t),expected)
            assert val('mk_action',t)==14 and val('mk_stun',t)==FREEZE_FIELDS-age
            assert val('mk_no_block',t)==1 and val('mk_damage_scale',t)==2 and val('mk_combo_hits',t)==2
            assert word('frozen_pose',t)==pose and val('attack_facing',t)==facing
        field();assert val('mk_action',t)!=14
        if air:
            assert val('mk_reaction',t)==40 and val('mk_combo_hits',t)==2 and val('mk_no_block',t)==1,'air thaw restarted reaction chores or lost no-block'
            for _ in range(120):
                field()
                if not val('mk_no_block',t):break
                assert val('mk_combo_hits',t)==2 and val('mk_damage_scale',t)==2
            else:raise AssertionError('air thaw never cleared flags at getup')
        assert not val('mk_damage_scale',t) and not val('mk_combo_hits',t) and not val('mk_react_blocks',t) and not val('mk_no_block',t),'back_to_normal did not clear thaw protection/counters'
        cases.append(dict(test='all 156 freeze fields, integer shake, retained fraction/pose/facing and thaw flags',player=p,mirror=mirror,air=air,fraction=fraction,wall=wall))
        print(f'Native freeze shake and thaw passed: player {t}, facing {facing}, air {air}, wall {wall}',flush=True)
    # A frozen object has no joystick loop that turns it when the opponent crosses.
    t,_=ice();facing=val('attack_facing',t);pose=word('frozen_pose',t)
    x=scene.world();x[0]=x[1]+40;scene.store('mk_x',struct.pack('<hh',*x));scene.face_players()
    pair('attack_facing',t,facing)
    desired[:]=[0,0]
    pair('mk_projectile',0,2);pair('mk_projectile_age',0,10);words('mk_projectile_x',0,(scene.camera()>>16)+160);words('mk_projectile_y',0,(-220)&65535)
    field()
    native=reactions['fighters'][1];root=struct.unpack('<4h',raw('mk_collision_root',8))[t*2:t*2+2]
    actual=struct.unpack('<8h',raw('mk_hurt_box',16))[t*4:t*4+4]
    assert actual==world_hurt(native['bounds'][pose],root,bool(facing),True),'frozen hurt box turned with opponent position'
    cases.append(dict(test='frozen pose keeps object facing after opponent crosses'))
    assert api.memory('SRAM',guard_address,16)==bytes([165])*16,'damage/freeze stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
