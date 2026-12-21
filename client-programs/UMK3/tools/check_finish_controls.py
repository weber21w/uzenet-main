"""Native finish_him_sequence retains the winner; dizzy_dude cannot block."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from source_damage_freeze import display_damage
from source_geometry import strike_geometry


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors'
    casts=json.loads((out/'casts.json').read_text())['fighters']
    strikes=json.loads((out/'extended.json').read_text())['fighters']
    pictures=json.loads((out/'reactions.json').read_text())['fighters']
    shots=json.loads((out/'specials.json').read_text())['projectiles']
    scene=Scene(api,symbols);desired=[0,0];cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n,max(2,p+1))[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):b=list(raw(n));b[p]=v;write(n,b)
    def words(n,p,v):b=bytearray(raw(n,4));struct.pack_into('<H',b,p*2,v&65535);write(n,b)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def begin(f,p):
        desired[:]=[0,0];reset(f);write('mk_match_done',[0]);write('mk_round_wins',[0,0]);pair('mk_round_wins',p,1)
        write('mk_round_winner',[255]);write('mk_flawless',[0]);write('mk_no_combos',[1]);write('mk_no_repell',[255])
        t=1-p;cam=scene.camera()>>16;points=[0,0]
        points[p]=(cam+(260 if p else 60))<<16;points[t]=(cam+(60 if p else 260))<<16
        scene.place_roots(points);scene.face_players()
        hud,fraction=display_damage(165);words('mk_damage',t,hud);pair('mk_psx_fraction',t,fraction)
        return t
    def kill_with_owned_projectile(f,slot,p):
        t=1-p;rule=strikes[slot]['strikes'][5]
        left,right,top,width,height,*_=strike_geometry(rule['box'],rule['flags'],0,0)
        face=val('attack_facing',p);target=(scene.q16(t)>>16)+48
        x=target-(right if face else left)-width//2
        y=-pictures[slot]['ground']+shots[slot]['initial_offset'][1]+shots[slot]['first_advance_offset'][1]
        pair('mk_projectile',p,f+1);pair('mk_projectile_age',p,10);pair('mk_projectile_flip',p,face)
        words('mk_projectile_x',p,x);words('mk_projectile_y',p,y);words('shot_fraction',p,0)
        field()
        assert val('mk_round_state')==5 and val('mk_round_winner')==p,(f,p,'projectile did not open finish window')
        assert word('mk_hits',p)==1 and val('mk_no_block',t) and not val('mk_button_mode',t)
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        for p in (0,1):
            for kind in ('cast','rush','jump'):
                t=begin(f,p)
                if kind=='jump':
                    desired[p]=16;field();desired[p]=0
                    assert val('mk_native_jump',p) and val('mk_stance',p)==4
                    before=val('mk_movement_step',p)
                else:
                    pair('mk_action',p,11 if kind=='cast' else 12);pair('mk_button_mode',p,0)
                    before=casts[slot]['release']+1 if kind=='cast' else 0
                    pair('mk_action_tick',p,before)
                kill_with_owned_projectile(f,slot,p)
                if kind=='jump':
                    assert val('mk_native_jump',p) and val('mk_stance',p)==4 and val('mk_movement_step',p)==before+1,(f,p,'winning jump was erased')
                else:
                    assert val('mk_action',p)==(11 if kind=='cast' else 12) and val('mk_action_tick',p)==before+1,(f,p,kind,'winner process was replaced')
                    assert not val('mk_button_mode',p)
                # The real process must either restore its ordinary buttons
                # or finish the match with its own remaining active strike.
                for elapsed in range(200):
                    if val('mk_round_state')!=5:break
                    if not val('mk_action',p) and not val('mk_native_jump',p) and val('mk_button_mode',p)&3:break
                    field()
                else:raise AssertionError((f,p,kind,'winner never recovered'))
                cases.append(dict(test='owned projectile KO preserves winner process and native return',fighter=f,player=p,controller=kind,recovery_fields=elapsed))
        print(f'Native finish-window winner processes passed for fighter {f}',flush=True)
    for f in (1,2,3,5):
        for p in (0,1):
            t=begin(f,p);cam=scene.camera()>>16;points=[0,0]
            points[p]=(cam+(190 if p else 130))<<16;points[t]=(cam+(130 if p else 190))<<16
            scene.place_roots(points);scene.face_players();desired[p]=512
            for _ in range(24):
                field()
                if val('mk_round_state')==5:break
            assert val('mk_round_state')==5,(f,p,'lethal kick fixture')
            assert val('mk_action',p) in (2,19),'lethal kick lost its controller'
            desired[t]=2048
            for _ in range(40):field()
            assert not val('mk_action',p) and val('mk_button_mode',p)&3
            assert val('mk_no_block',t) and not word('mk_blocks',t)
            # The lethal kick pushed the loser beyond punch range. Place the
            # next contact at elbow range so this tests the no-block rule.
            cam=scene.camera()>>16;points[p]=(cam+(175 if p else 125))<<16;points[t]=(cam+(125 if p else 175))<<16
            scene.place_roots(points)
            # Keep the killer's HK held; a fresh HP is accepted without a
            # synthetic all-buttons-open gate. Native two-open filtering still
            # applies independently to each physical switch.
            desired[p]=512|2;field()
            assert val('mk_action',p),(f,p,'held killer button hid fresh finisher')
            for _ in range(24):
                if val('mk_round_state')!=5:break
                field()
            assert val('mk_round_state') in (1,2) and word('mk_hits',p)>=2,(f,p,'finishing contact',[(n,list(raw(n,4 if n in ('mk_hits','mk_damage') else 2))) for n in ('mk_round_state','mk_action','mk_action_tick','mk_strike_kind','mk_hit_latched','mk_no_block','mk_hits','mk_damage')])
            assert not word('mk_blocks',t),(f,p,'dizzy opponent blocked finishing strike')
            cases.append(dict(test='held killer HK permits fresh HP; dizzy cannot block finisher',fighter=f,player=p))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'finish-control stack guard overwritten'
    print(f'Native finish control checks passed: {len(cases)} cases',flush=True)
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
