"""Round completion, native victory clocks and announcer choices on real AVR."""
import json,os,struct
from pathlib import Path
OUT=Path(os.environ.get('UMK3_CHECK_ASSETS',Path(__file__).resolve().parents[1]/'build/actors'))


def exercise(api,symbols,reset,only=None):
    if only=='finish':
        from check_finish_controls import exercise as finish
        return finish(api,symbols,reset)
    records=json.loads((OUT/'victory.json').read_text())['fighters'];cases=[]
    names={r['engine_slot']:r['name'] for r in json.loads((OUT/'psx.json').read_text())['fighters']}
    clips={r['name']:n for n,r in enumerate(json.loads((OUT/'audio.json').read_text())['clips'])}
    desired=[0,0]
    from native_fixture import Scene
    from native_picture import Pictures
    scene=Scene(api,symbols)
    pictures=Pictures(OUT)
    def shown_animation(p,animation):return pictures.shown(scene,p) in pictures.animation(val('mk_fighter',p),animation)
    def read(n,count=2):return scene.read(n,count)
    def val(n,p=0):return read(n)[p]
    def word(n):return int.from_bytes(read(n),'little')
    def write(n,v):scene.write(n,v)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def shown_scene():
        if 'draw_front' in symbols:run('mk_world_clock_ready')
        run('mk_presented')
    def quiet():
        write('spiram_adpcm_sfx_active',[0,0]);write('spiram_adpcm_sfx_volume',[0,0])
        write('sfx_left',[0]*4);write('queued_name',[255]);write('mk_sfx',[255])
    def begin(f):
        desired[:]=[0,0];reset(f);quiet()
        write('mk_match_done',[0]);write('mk_round_wins',[0,0]);write('mk_round_winner',[255])
        write('mk_flawless',[0]);write('mk_no_combos',[1]);write('mk_x',[0,112])
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for index,record in ([] if only=='contacts' else enumerate(records)):
        stale=(11,12,19,14)[index%4]
        f=record['engine_slot']
        for p in (0,1):
            for damage in (0,1):
                begin(f);t=1-p;health=[100,100];health[p]=damage
                write('mk_damage',struct.pack('<HH',*health));write('mk_round_winner',[p])
                write('mk_round_state',[1]);write('mk_round_tick',[29,0]);write('mk_ending_done',[1,1])
                for n,value in [('mk_action',stale),('mk_reaction',1),('mk_native_jump',1),('mk_stance',4),
                        ('mk_jump_height',30),('mk_launch_height',30),('mk_running',1),('mk_prop_ready',1),('mk_air_chain',1)]:
                    values=[0,0];values[p]=value;write(n,values)
                effects=word('audio_effects');field()
                assert val('mk_round_state')==2 and val('mk_round_wins',p)==1
                assert val('mk_flawless')==int(damage==0)
                assert word('audio_effects')==effects+1 and val('audio_sfx_last')==clips['wins-'+names[f].lower().replace(' ','-')],(f,p,'winner announcement')
                for n in ('mk_action','mk_reaction','mk_native_jump','mk_stance','mk_jump_height','mk_launch_height','mk_running','mk_prop_ready','mk_air_chain'):
                    assert val(n,p)==0,(f,p,n,'finisher controller survived victory')
                expanded=[frame for frame,ticks in enumerate(record['ticks']) for _ in range(ticks)]
                for age,frame in enumerate(expanded):
                    if age:field()
                    assert val('mk_ending_step',p)==frame,(f,p,age,'native victory frame duration')
                    assert not val('mk_ending_done',p),'victory ended before last native sleep'
                field();assert val('mk_ending_done',p) and val('mk_ending_step',p)==len(record['frames'])-1
                # The independent display can still be finishing the prior scene.
                # Keep the exact logic-field assertions above, then sample a
                # scene prepared after the native victory cursor completed.
                if 'draw_front' in symbols:
                    # Isolate the final-image probe from the independent
                    #120-field announcer transition, tested immediately below.
                    write('mk_round_tick',[0,0]);run('mk_world_clock_ready')
                run('mk_presented')
                assert pictures.shown(scene,p)==record['frames'][-1],(f,p,damage,'final native victory picture',pictures.shown(scene,p),record['frames'][-1])
                quiet();write('mk_round_tick',[119,0]);effects=word('audio_effects');field()
                if damage==0:
                    assert val('mk_round_state')==6 and val('audio_sfx_current')==28 and val('spiram_adpcm_sfx_active'),(f,p,'flawless announcer lane',val('mk_round_state'),list(read('audio_sfx_current')))
                    started=(word('audio_effects')-effects)&65535
                    assert started in (1,2),'flawless did not start exactly one announcer clip'
                    if started==2:
                        assert val('audio_sfx_lane')==1 and 46<=val('audio_sfx_last')<=49,'extra simultaneous sound was not the native corpse thud'
                    assert val('mk_ending_step',p)==len(record['frames'])-1,'flawless restarted victory'
                else:
                    assert val('mk_round_state')==3 and word('audio_effects')==effects,'damaged winner announced flawless'
                cases.append(dict(fighter=f,player=p,damage=damage,test='finisher cleanup, all native victory fields, ordinary/perfect announcement'))
        print(f'Victory animation and announcer checks passed for fighter {f}',flush=True)
    # Actual contact -> death reaction -> victory, plus a second-round finish.
    for finish in (False,True):
        begin(1);write('mk_x',[44,74]);write('mk_damage',[1,0,99,0])
        write('mk_round_wins',[int(finish),0]);desired[0]=512
        for _ in range(40):
            field()
            if word('mk_hits'):break
        assert word('mk_hits') and val('mk_round_state')==(5 if finish else 1),'lethal native kick did not end round'
        desired[0]=0
        if finish:
            # Keep the finish window, release the first kick, then hit again.
            for _ in range(40):field()
            write('mk_x',[44,74]);desired[0]=512
            for _ in range(40):
                field()
                if val('mk_round_state')==1:break
            assert val('mk_round_state')==1,('finishing hit did not leave finish window',[(n,list(read(n,4 if n in ('mk_hits','mk_damage','mk_x','mk_round_tick') else 2))) for n in ('mk_round_state','mk_round_tick','mk_action','mk_action_tick','mk_strike_kind','mk_hit_latched','mk_hits','mk_damage','mk_x','mk_stance','mk_reaction','mk_button_mode','previous','previous2')])
            desired[0]=0
        for _ in range(240):
            field()
            if val('mk_round_state')==2:break
        assert val('mk_round_state')==2 and val('mk_action')==0,'lethal strike held its last attack frame'
        shown_scene();assert shown_animation(0,13)
        cases.append(dict(test='actual native lethal kick and victory',finish_window=finish))
    # Let the finish window expire with an outstanding attack controller.
    begin(3);write('mk_damage',[1,0,100,0]);write('mk_round_wins',[1,0]);write('mk_round_winner',[0])
    write('mk_round_state',[5]);write('mk_round_tick',[239,0]);field()
    assert val('mk_round_state')==1
    for _ in range(180):
        field()
        if val('mk_round_state')==2:break
    assert val('mk_round_state')==2 and val('mk_action')==0
    shown_scene();assert shown_animation(0,13)
    cases.append(dict(test='finish-window expiration still enters native victory'))
    for p in (0,1):
        begin(3);health=[50,50];health[p]=0
        write('mk_damage',struct.pack('<HH',*health));write('mk_timer',[0])
        values=[0,0];values[p]=1;write('mk_reaction',values);write('mk_native_jump',values)
        values[p]=14;write('mk_action',values);field()
        assert val('mk_timeout') and val('mk_round_state')==2 and val('mk_round_winner')==p
        assert not val('mk_flawless') and not val('mk_reaction',p) and not val('mk_action',p)
        shown_scene();assert shown_animation(p,13) and shown_animation(1-p,37)
        cases.append(dict(player=p,test='timeout cancels winner reaction and jump, native winner/dizzy pictures, no flawless'))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'victory stack overwrote SRAM guard'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
