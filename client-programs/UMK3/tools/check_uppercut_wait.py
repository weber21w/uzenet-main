"""MKSTAT upcut_wait: native height, mandatory sleep, escape and winner order."""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols);cases=[]
    normals=json.loads((out/'combat.json').read_text())['fighters'];fighters=(1,2,3,5)
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():run('mk_input_ready');scene.write('mk_input_raw',[0]*4);run('mk_simulated')
    def airborne(t,distance):
        pair('mk_action',t,0);pair('mk_native_jump',t,1);pair('mk_native_y',t,-distance);pair('mk_jump_fields',t,40);pair('mk_movement_step',t,10);pair('mk_stance',t,4);pair('mk_jump_height',t,distance*2//3);pair('mk_launch_height',t,0)
    def setup(slot,p,mode):
        f=fighters[slot];mirror=bool((slot+p+mode)&1);reset(f,mirror);t=1-p;other=fighters[(slot+1)%4]
        for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,other)
        base=scene.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))<<16;points[t]=points[p]+(-160 if mirror else 160)*65536
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[p if mode&1 else t])
        r=normals[slot]['normals'][4];pair('mk_action',p,5);pair('mk_strike_kind',p,4);pair('mk_skill_step',p,mode);pair('mk_skill_tick',p,r['startup_ticks']);pair('mk_hit_latched',p,1);pair('mk_button_mode',p,0);pair('mk_no_block',p,1)
        return r,t,mirror
    def picture(p,r,mode,age):return word('mk_dispatch_pose',p)==r['streams'][mode][age][0]
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate(fighters):
        for mode in range(3):
            for p in (0,1):
                r,t,mirror=setup(slot,p,mode);retract=r['lengths'][mode]-4
                pair('mk_action_tick',p,retract-1);airborne(t,100)
                field();assert val('mk_action_tick',p)==retract and picture(p,r,mode,retract-1),'mandatory sleep must occur before the first height test'
                airborne(t,69);field()
                assert val('mk_action_tick',p)==retract and picture(p,r,mode,retract-1),'native distance69 must wait even on a whiff/block or native jump with no launch_height'
                assert val('mk_no_block',p)==1
                airborne(t,68);field()
                assert val('mk_action_tick',p)==retract+1 and picture(p,r,mode,retract),'native distance68 must retract on this wake, without one extra sleep'
                for _ in range(3):field()
                assert val('mk_action',p)==5 and val('mk_action_tick',p)==r['lengths'][mode] and val('mk_no_block',p)==1
                field();assert not val('mk_action',p) and not val('mk_no_block',p),'uppercut terminal wake'
                cases.append(dict(test='mandatory wait then native69/68 boundary and exact four-field retract',fighter=f,player=p,outcome=mode,mirror=mirror))
                r,t,mirror=setup(slot,p,mode);retract=r['lengths'][mode]-4;pair('mk_action_tick',p,retract)
                pair('mk_action',t,14);pair('mk_stun',t,250);words('frozen_pose',t,0);words('mk_prop_y',t,-180);pair('mk_launch_height',t,120)
                field();assert val('mk_action_tick',p)==retract+1 and picture(p,r,mode,retract),'ACT_FROZEN must break the wait regardless of height'
                cases.append(dict(test='frozen high opponent escapes upcut_wait',fighter=f,player=p,outcome=mode,mirror=mirror))
                r,t,mirror=setup(slot,p,mode);retract=r['lengths'][mode]-4;pair('mk_action_tick',p,retract-1);airborne(t,100)
                scene.write('mk_round_state',[5]);scene.write('mk_round_winner',[p]);scene.write('mk_round_tick',[0,0])
                field();assert val('mk_action_tick',p)==retract+1 and picture(p,r,mode,retract),'nonzero winner_status must skip the whole mandatory wait'
                for _ in range(3):field()
                field();assert not val('mk_action',p),'winner skip did not shorten return by exactly one sleep'
                cases.append(dict(test='winner present at wait entry skips the mandatory sleep and height loop',fighter=f,player=p,outcome=mode,mirror=mirror))
                r,t,mirror=setup(slot,p,mode);retract=r['lengths'][mode]-4;pair('mk_action_tick',p,retract);airborne(t,100)
                scene.write('mk_round_state',[5]);scene.write('mk_round_winner',[p]);scene.write('mk_round_tick',[0,0])
                field();assert val('mk_action_tick',p)==retract and picture(p,r,mode,retract-1),'winner status is tested only before entering the wait, not on later loop wakes'
                cases.append(dict(test='winner arriving after wait entry does not bypass an existing sleep loop',fighter=f,player=p,outcome=mode,mirror=mirror))
        print(f'Native uppercut sleep/height/frozen/winner boundaries passed: {f}',flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'uppercut wait stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
