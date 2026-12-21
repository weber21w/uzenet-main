"""Native landing transitions and input boundaries through the actual AVR.

Inject per-field pad snapshots at the existing FIFO consumer, as in the combo
and punch checks. check_input_run independently verifies physical pad capture.
"""
import json,struct
from pathlib import Path
OUT=Path(__file__).resolve().parents[1]/'build/actors'
FIGHTERS=(1,2,3,5)


def exercise(api,symbols,reset,only=None):
    data=json.loads((OUT/'actions.json').read_text());cases=[];desired=[0,0]
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=2):return scene.read(n,count)
    def val(n,p=0):return read(n)[p]
    def word(n,p=0):return int.from_bytes(read(n,4)[2*p:2*p+2],'little')
    def write(n,v):scene.write(n,v)
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def position():return scene.q4(0)
    def setup(f=1,kind=0,mirror=False,held=0):
        desired[:]=[held,0];reset(f,mirror)
        write('mk_camera',[48]);write('mk_x',[72,47] if mirror else [40,65])
        write('position_fraction',[0,0]);write('attack_facing',[int(mirror),int(not mirror)])
        record=data['fighters'][FIGHTERS.index(f)]
        if isinstance(kind,int):
            write('mk_action',[8+(kind&1),0]);write('mk_action_tick',[7,0])
            write('mk_stance',[4,0]);write('mk_launch_height',[16,0])
            write('jump_dx',[(-24 if mirror else 24) if kind>=2 else 0,0]);field()
            assert val('mk_skill_step')==1 and val('mk_hit_latched'),(f,kind,mirror,'air contact failed')
            program=record['programs'][record['air'][kind]]
        elif kind.startswith('base'):
            write('mk_x',[112,0] if mirror else [0,112]);write('mk_native_jump',[1,0])
            write('mk_jump_fields',[40,40]);write('mk_movement_step',[39,0]);write('mk_stance',[4,0])
            write('jump_dx',[(-24 if mirror else 24) if kind=='base-angle' else 0,0])
            field();assert val('mk_movement_step')==40
            field();assert val('mk_movement_step')==41 and val('mk_native_jump')
            program=None
        else:
            if kind=='square-miss':
                write('mk_action',[12,14]);write('mk_stun',[0,250]);write('mk_launch_height',[0,180])
                field();program=record['programs'][record['miss']]
            else:
                if kind=='ball-block':desired[1]=2048
                if kind=='square-contact':
                    write('mk_action',[12,14]);write('mk_stun',[0,250]);write('mk_launch_height',[0,40])
                else:write('mk_action',[12,0])
                write('mk_action_tick',[7 if f==1 else 9,0]);field()
                assert val('mk_hit_latched'),(f,kind,'special contact failed')
                program=record['programs'][record['block' if kind=='ball-block' else 'hit']]
            assert program['name']==kind,(program['name'],kind)
        if program is not None:
            # Exercise the existing falling/clamp path immediately before its
            # recorded landing. Full natural flights remain in check_actions.
            write('mk_action_tick',[program['landing']-(bool(program['flags']&1)),0]);field()
            assert val('mk_native_jump') and val('mk_movement_step')==41,(f,kind,'landing did not transfer')
            assert val('mk_action')==0 and not val('mk_prop_ready') and not word('mk_prop_y')
        desired[1]=0
        write('mk_x',[72,7] if mirror else [40,105]);write('position_fraction',[0,0])
        assert not val('mk_native_y') and not val('mk_jump_height') and not val('mk_stance')
        angle=kind=='base-angle' if program is None else program['landing_control']=='angle'
        return 3 if angle else 6
    def wait_landing(length):
        for n in range(1,length+1):
            assert val('mk_native_jump') and val('mk_movement_step')==40+n
            assert val('mk_action')==0 and not val('mk_stance') and not val('mk_jump_height')
            if n<length:field()
        field();assert not val('mk_native_jump')
    families=[(f,k,bool((slot+k)&1)) for slot,f in enumerate(FIGHTERS) for k in range(4)]
    families += [(1,'ball-hit',False),(1,'ball-block',True),(3,'square-miss',False),(3,'square-contact',True),
                 (1,'base-up',False),(1,'base-angle',True)]
    if only=='smoke':families=[families[i] for i in (0,2,16,18,19)]
    if only!='edges':
        for f,kind,mirror in families:
            modes=(0,) if only=='smoke' else (0,2,2048)
            for key in modes:
                length=setup(f,kind,mirror)
                if not key:
                    before=position();wait_landing(length)
                    assert position()==before,'landing moved without directional input'
                else:
                    desired[0]=key;field();assert not val('mk_native_jump')
                    assert val('mk_action')==(1 if key==2 else 0) and val('mk_stance')==(0 if key==2 else 2)
                cases.append(dict(fighter=f,kind=kind,mirror=mirror,test='landing enables fresh attack/block' if key else 'complete native landing sleep',button=key,fields=length))
            print(f'Landing passed: fighter {f}, {kind}',flush=True)
    if only!='smoke':
        for kind in ('base-up','base-angle',0,2):
            length=setup(kind=kind,held=2048)
            field();assert val('mk_native_jump') and not val('mk_stance'),'held Block canceled before a fresh close'
            desired[0]=0;field();field();desired[0]=2048;field()
            assert not val('mk_native_jump') and val('mk_stance')==2
            cases.append(dict(kind=kind,test='held Block waits; release/press cancels'))
        for kind in (0,2):
            length=setup(kind=kind,held=2);wait_landing(length)
            field();assert val('mk_action')==0,'held punch autofired after landing'
            cases.append(dict(kind=kind,test='held punch does not become a new ground attack'))
            length=setup(kind=kind);desired[0]=128|1024;before=position()
            for n in range(1,length):
                field();assert val('mk_native_jump') and val('mk_stamina')==48 and not val('mk_running')
                assert position()==before,'Run moved during the landing sleep'
            field()
            assert not val('mk_native_jump') and not val('mk_running') and val('mk_stamina')==48
            assert position()==before,'JOY_ENTRY must sleep before dispatching held Run'
            field();assert val('mk_running') and val('mk_stamina')==48 and position()>before
            field();assert val('mk_stamina')==47 and val('mk_run_delay')==39
            cases.append(dict(kind=kind,test='Run waits for landing without draining stamina'))
            for key in (16,32):
                length=setup(kind=kind);desired[0]=key
                for n in range(1,length):
                    field();assert val('mk_native_jump') and val('mk_movement_step')==41+n
                field()
                if key==16:
                    assert not val('mk_native_jump'),'JOY_ENTRY must sleep before held Up'
                    field();assert val('mk_native_jump') and val('mk_movement_step')==1
                else:assert not val('mk_native_jump') and val('mk_stance')==1
                cases.append(dict(kind=kind,test='direction waits through landing',button=key))
        for kind in ('base-up','base-angle',0,2):
            setup(kind=kind)
            write('mk_x',[64,44]);scene.face_players();write('mk_action',[0,0]);write('mk_reaction',[0,0]);write('mk_guard_stun',[0,0])
            write('mk_launch_height',[0,0]);write('mk_stun',[0,0]);write('mk_button_mode',[0,1]);write('mk_react_pending',[0,0]);desired[1]=1;field()
            assert val('mk_throw_owner')==2 and val('mk_action')==17,('allow_moves landing incorrectly refused throw',kind,{n:list(read(n,2)) for n in ('mk_action','mk_native_jump','mk_stance','mk_movement_step','mk_no_block','mk_unthrowable','attack_facing','mk_dispatch_face','mk_dispatch_first')},list(read('mk_x',2)),scene.camera())
            cases.append(dict(kind=kind,test='human landing is grounded and throwable after allow_moves'))
        # Slide and flying-kick recovery use mframew, not jump-land allow_moves.
        for f in (2,5):
            desired[:]=[0,0];reset(f);write('mk_x',[0,112]);write('attack_facing',[0,1]);write('mk_action',[12,0]);field()
            write('mk_x',[40,75]);write('mk_action_tick',[9 if f==2 else 8,0]);field()
            assert val('mk_hit_latched'),(f,'locked recovery fixture missed',list(read('mk_x')),list(read('mk_action')),list(read('mk_action_tick')))
            record=data['fighters'][FIGHTERS.index(f)];program=record['programs'][record['hit']]
            write('mk_action_tick',[program['length']-2,0]);desired[0]=2;field()
            assert val('mk_action')==12 and not val('mk_native_jump'),'mframew recovery gained an early cancel'
            cases.append(dict(fighter=f,test='slide/flying kick recovery stays locked'))
        print('Landing boundary, held-input, stamina and throw checks passed',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'landing stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
