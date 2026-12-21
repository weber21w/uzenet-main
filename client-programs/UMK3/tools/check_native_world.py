"""Original world-space boundaries and camera on the actual AVR.

These fixtures write signed world coordinates directly; unlike the older
screen-position fixtures, they never treat the viewport as a collision wall.
"""
import json,struct,os
from pathlib import Path
from source_world import camera_step,SCROLL_SPEEDS
OUT=Path(__file__).resolve().parents[1]/'build/actors'


def exercise(api,symbols):
    stages=json.loads((OUT/'world.json').read_text())['stages'];cases=[];desired=[0,0]
    def raw(n,size=2):return api.memory('SRAM',symbols[n],size)
    def get(n,size=1,signed=False):return int.from_bytes(raw(n,size),'little',signed=signed)
    def write(n,data):api.command(f'WRITE_MEM SRAM {symbols[n]&4095} '+' '.join(str(v&255) for v in data))
    def values(n,v,fmt='B'):write(n,struct.pack('<'+fmt*len(v),*v))
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
    def field():
        run('mk_input_ready');values('mk_input_raw',desired,'H');run('mk_simulated')
    def roots():
        x=struct.unpack('<hh',raw('mk_x',4));frac=raw('position_fraction',2);rem=struct.unpack('<HH',raw('mk_motion_remainder',4))
        return [(x[i]*16+frac[i])*8192+rem[i]+48*65536 for i in range(2)]
    def place(points):
        x=[p-48*65536 for p in points]
        values('mk_x',[p>>17 for p in x],'h');values('position_fraction',[(p>>13)&15 for p in x]);values('mk_motion_remainder',[p&8191 for p in x],'H')
    def setup(stage=2,points=None,camera=None):
        desired[:]=[0,0]
        values('mk_fighter',[1,1]);values('mk_roster',[1,1]);values('mk_button_mode',[1,1]);values('oldmotion',[0,0]);values('oldfighter',[1,1]);values('mk_motion',[0,0]);values('mk_game_mode',[1]);values('mk_round_state',[0]);values('mk_round_tick',[0],'H');values('mk_timer',[99]);values('mk_timeout',[0]);values('mk_stage',[stage])
        values('mk_no_repell',[255]);values('corner_transfer',[0]);values('mk_throw_owner',[0]);values('mk_throw_tick',[0]);values('mk_no_combos',[0])
        for n in ['mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_movement_step','mk_movement_tick','mk_movement_done','mk_jump_height','mk_launch_height','mk_guard_stun','mk_ending_step','mk_ending_tick','mk_ending_done','mk_blood_age','mk_skill_step','mk_skill_tick','mk_stun','mk_projectile','mk_projectile_age','mk_running','mk_run_delay','mk_run_tick','mk_reaction','mk_react_age','mk_react_elapsed','mk_prop_ready','mk_native_jump','mk_native_y','mk_walk_tick','mk_punch_variant','mk_punch_pending','mk_combo_phase','mk_combo_outcome','mk_combo_buttons','mk_combo_last','mk_combo_node','mk_combo_hits','mk_damage_scale','mk_no_block','mk_air_chain','mk_react_blocks','mk_idle_age','motion_age','motion_total','motion_last_age']:
            values(n,[0,0])
        for n in ['mk_damage','mk_hits','mk_blocks','mk_prop_y','mk_jump_fraction','previous','previous2','native_walk_saved','motion_history']:values(n,[0,0],'H')
        values('mk_command_velocity',[0,0],'i');values('mk_object_velocity',[0,0],'i');values('mk_stamina',[48,48]);values('mk_psx_fraction',[83,83])
        r=stages[stage]['physics'];camera=(r['initial']<<16) if camera is None else camera
        values('mk_camera',[camera],'i');points=points or [(r['initial']+76)<<16,(r['initial']+243)<<16];place(points)
        face=points[0]>points[1];values('attack_facing',[int(face),int(not face)]);values('native_walk_saved',[32768 if face else 0,0 if face else 32768],'H')
    def load(stage):
        desired[:]=[0,0];values('mk_stage',[stage]);values('mk_game_mode',[1]);values('mk_round_state',[0])
        for _ in range(12):
            run('mk_presented')
            if get('mk_world_loaded')==stage:return
        raise AssertionError(('native arena did not load',stage))
    guard=symbols['__bss_end']&4095;write_data=' '.join(['165']*16)
    api.command(f'WRITE_MEM SRAM {guard} {write_data}')
    for stage,record in enumerate(stages):
        load(stage);r=record['physics']
        # RoundBegin must use set_x_woff: world+SCX(0x60), world+319-SCX(0x60).
        setup(stage);values('mk_round_state',[6]);values('mk_round_tick',[89],'H');values('mk_sfx',[255]);values('mk_round_wins',[0,0]);values('mk_match_done',[0]);field()
        assert roots()==[(r['initial']+76)<<16,(r['initial']+243)<<16],(stage,'native round starts',roots())
        assert get('mk_camera',4,True)==r['initial']<<16
        cases.append(dict(stage=record['name'],test='native symmetric round start and signed camera origin'))
        for edge in ('left','right'):
            bound=r['player_'+edge];sign=-1 if edge=='left' else 1
            points=[((bound+sign*13)<<16)+41111,((bound-sign*100)<<16)+54321]
            setup(stage,points,r[edge]<<16);field()
            assert roots()==[(bound<<16)+41111,points[1]],(stage,edge,'integer clamp retained fraction',roots(),points)
            cases.append(dict(stage=record['name'],test='native stage clamp keeps all fractional bits',edge=edge,bound=bound))
        print('Native stage bounds/start passed: '+record['title'],flush=True)
    # Exact camera table and fractional worldtlx. Inject the desired velocities
    # at the actual scroller boundary to isolate the native camera callback.
    load(2);r=stages[2]['physics'];base=(r['initial']<<16)+12345
    for velocity in [0,*SCROLL_SPEEDS,0xb0000]:
        points=[(r['initial']+260)<<16,(r['initial']+310)<<16]
        setup(2,points,base);run('mk_input_ready');values('mk_input_raw',[0,0],'H');run('mk_camera_ready')
        values('native_velocity',[velocity,0],'i');run('mk_simulated')
        expected=camera_step(base,points,[velocity,0],r['left'],r['right'])
        assert get('mk_camera',4,True)==expected,(velocity,'camera speed',get('mk_camera',4,True),expected)
        assert roots()==[points[0]+velocity,points[1]],('camera must never rebase fighter world coordinates',roots(),points,velocity)
        cases.append(dict(test='native camera speed table and fractional position',velocity=velocity,camera=expected))
    # gravity_n_bounds tests the previous integer position before integrating.
    # At either edge, a crossing field may overshoot; the next field clamps the
    # integer only and stops outward velocity, retaining the crossing fraction.
    for mirror in (False,True):
        bound=r['player_left' if mirror else 'player_right'];sign=-1 if mirror else 1
        start=((bound-sign)<<16)+12345
        setup(2,[start,start-sign*100*65536],r['left' if mirror else 'right']<<16)
        desired[:]=[64 if mirror else 128,0];field()
        crossing=roots()[0]
        assert crossing<(bound<<16) if mirror else crossing>(bound<<16)
        field()
        assert roots()[0]==(bound<<16)+(crossing&65535),('corner clamps on following field',mirror,roots(),crossing)
        cases.append(dict(test='original integration order permits one crossing then preserves fractional wall position',mirror=mirror))
    for no_repell in (0,255):
        setup(2,[(400<<16)+12345,(660<<16)+54321]);values('mk_no_repell',[no_repell]);field()
        assert roots()==[(408<<16)+12345,(652<<16)+54321],('screen-distance correction',no_repell,roots())
        cases.append(dict(test='243-pixel screen-distance cap also applies with no-repell',no_repell=no_repell))
    setup(2,[400<<16,648<<16]);desired[:]=[64,128];field()
    assert roots()==[402<<16,646<<16],('outward motion must stop at screen-distance cap',roots())
    cases.append(dict(test='maximum separation stops outward movement and halves integer error'))
    # The world continues beyond the old 224-pixel viewport-root clamp.
    setup(2,[400<<16,560<<16]);desired[:]=[128,128]
    old=roots()
    for _ in range(50):field()
    assert roots()[1]>old[1]+80*65536,('walking still hit an inherited viewport wall',roots(),old)
    assert get('mk_camera',4,True)>r['initial']<<16
    cases.append(dict(test='fighters traverse native world while the camera follows'))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'native world stack guard overwritten'
    print(f'Native world checks passed: {len(cases)} cases',flush=True)
    return dict(passed=True,cases=cases,stack_guard_bytes=16,stages=len(stages))
