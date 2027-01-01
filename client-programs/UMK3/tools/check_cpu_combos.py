"""Real CPU pad decisions enter elbows/knees and continue after four sleeps.

Only the CPU's random seed/cadence and initial scene are arranged. Attacks,
contacts, combo entry, automatic continuation, damage and recovery all execute
in the current ROM. This fixture explicitly selects the existing Normal
profile; the separate instruction model checks all internal profiles.
"""
import json,struct
from native_fixture import Scene
from native_picture import asset_dir


def exercise(api,symbols,reset):
    s=Scene(api,symbols);data=json.loads((asset_dir()/'combos.json').read_text());cases=[]
    def val(n,p=0):return s.raw(n,p+1)[p]
    def word(n,p=0):return int.from_bytes(s.raw(n,(p+1)*2)[p*2:p*2+2],'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():run('mk_input_ready');s.store('mk_input_raw',bytes(4));run('mk_simulated')
    assert 'mk_difficulty' in symbols,'The candidate must retain its runtime difficulty selector'
    for slot,fighter in enumerate((1,2,3,5,6,4,7,8)):
        for mirror in (False,True):
            for knee in (False,True):
                reset(fighter,mirror);s.store('mk_difficulty',[1]);s.write('mk_no_repell',[255]);s.write('mk_x',[64,40] if mirror else [40,64]);s.face_players()
                # Inverse of the adapted planner's byte roll, for its actual
                # HP or HK close-button decision; no action state is injected.
                chosen=36 if knee else 4
                s.store('cpu_random',[((chosen-43)*241)&255]);s.store('cpu_tick',[7])
                for n in ('cpu_seen','cpu_plan','cpu_guard'):s.store(n,[0])
                s.store('cpu_special_cooldown',[255]);s.store('mk_game_mode',[0]);s.store('previous',bytes(4));s.store('previous2',bytes(4))
                trace=[]
                for n in range(32):
                    field();trace.append((val('mk_action',1),val('mk_combo_phase',1),val('mk_action_tick',1)))
                    if n==0:assert word('mk_cpu_keys')==(512 if knee else 2),(fighter,mirror,knee,'planner pad')
                    if val('mk_action',1)==19:break
                else:raise AssertionError((fighter,mirror,knee,'real CPU input did not enter native close combo',trace))
                assert val('mk_combo_phase',1)==1 and val('mk_action_tick',1)==1
                assert val('mk_combo_node',1)==data['fighters'][slot]['roots'][int(knee)]
                before=word('mk_hits',1);timeline=[]
                for age in (2,3,4):
                    field();timeline.append((val('mk_combo_phase',1),val('mk_action_tick',1)))
                    assert timeline[-1]==(1,age),(fighter,mirror,knee,'four-field wait',timeline)
                field();timeline.append((val('mk_combo_phase',1),val('mk_action_tick',1)))
                assert timeline[-1]==(2,1),(fighter,mirror,knee,'Normal CPU did not take native combo branch',timeline)
                assert word('mk_cpu_keys')==0,'drone continuation needed no new pad edge'
                for n in range(50):
                    field()
                    if word('mk_hits',1)>before:break
                else:raise AssertionError((fighter,mirror,knee,'first native combo follow-up did not hit'))
                cases.append(dict(fighter=fighter,mirror=mirror,starter='knee' if knee else 'elbow',native_difficulty=4,wait_and_accept=timeline,hits=word('mk_hits',1),damage=word('mk_damage',0)))
        print('CPU controller-driven close combo passed:',fighter,flush=True)
    return dict(passed=True,cases=cases,scope='32 real Normal-CPU HP/HK decisions, both directions, all eight fighters; native close contact, four sleeps, automatic graph entry with no new input, and successful follow-up damage. Initial scene/random seed/cadence are arranged; original AI policy/RNG and UMK3-expanded graphs remain unverified.')
