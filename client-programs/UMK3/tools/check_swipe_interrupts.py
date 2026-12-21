"""Native power is air-strike priority, while ordinary reactions clear it."""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols);cases=[]
    reactions=json.loads((out/'reactions.json').read_text())['fighters'][0]['reactions']
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def setup(p,mirror,first):
        reset(1,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))<<16;points[1-p]=points[p]+(-60 if mirror else 60)*65536
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[first])
        words('motion_history',p,0x23 if mirror else 0x21);pair('motion_age',p,30);pair('motion_total',p,2);pair('motion_last_age',p,0)
        field(p,2);assert val('mk_action',p)==13 and val('native_power',p)==4
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
        for mirror in (False,True):
            for first in (p,1-p):
                for attack in ('ground','knife','ice'):
                    setup(p,mirror,first);t=1-p;pair('mk_action_tick',p,5)
                    if attack=='ground':
                        pair('mk_action',t,1);pair('mk_strike_kind',t,0);pair('mk_action_tick',t,9);pair('mk_button_mode',t,0)
                    else:
                        if attack=='ice':
                            for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,2)
                        pair('mk_projectile',t,3 if attack=='ice' else 2);pair('mk_projectile_age',t,10);pair('mk_projectile_flip',t,int(not mirror))
                        words('mk_projectile_x',t,(scene.q16(p)>>16)+48+((80 if not mirror else -80) if attack=='ice' else 0));words('mk_projectile_y',t,-50)
                    field(p)
                    assert word('mk_hits',t)==1,(p,mirror,first,attack,'swipe power incorrectly protected against a ground/projectile strike')
                    if first==p:
                        assert val('mk_react_pending',p),'later attack must queue interruption until next own visit'
                        assert val('native_power',p)==4,'fastxfer must not run reaction chores before own visit'
                        field(p)
                    assert not val('native_power',p) and val('mk_action',p)!=13,'reaction chores did not clear anti-air power'
                    cases.append(dict(test='power does not prevent ground/knife/ice; queued chores clear on own visit',player=p,mirror=mirror,first=first,attack=attack))
            setup(p,mirror,p);pair('native_power',p,0);pair('mk_action_tick',p,46);pair('mk_react_pending',p,178);field(p)
            assert val('mk_reaction',p)==50 and val('native_power',p)==0 and val('mk_no_block',p)==1,'queued bare fastxfer must supersede terminal swipe cleanup'
            cases.append(dict(test='pending Ken wins against terminal mframew return without running back_to_normal',player=p,mirror=mirror))
            # Native getup/back_to_normal and allow_moves clear the same byte.
            for jump in (False,True):
                setup(p,mirror,p)
                if jump:
                    pair('mk_action',p,0);pair('mk_no_block',p,0);pair('mk_native_jump',p,1);pair('mk_stance',p,4);pair('mk_jump_fields',p,40);pair('mk_movement_step',p,40);pair('mk_button_mode',p,3)
                else:
                    pair('mk_react_pending',p,9);field(p);pair('native_power',p,4);pair('mk_react_age',p,reactions[16]['getup']-1);words('mk_prop_y',p,0);pair('mk_launch_height',p,0)
                field(p);assert not val('native_power',p),'getup or landing allow_moves leaked power'
                cases.append(dict(test='getup/landing reset native power',player=p,mirror=mirror,jump=jump))
    assert raw('__bss_end',16)==bytes([165])*16,'swipe interrupt stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
