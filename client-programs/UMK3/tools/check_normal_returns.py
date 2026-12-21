"""MKANI final sleep, retract_strike and MKJOY normal returns on actual AVR.

Late-process fixtures isolate the final wake without deriving expectations
from mk_recover or the former early-cleanup implementation. The ordinary
normal suite separately drives commands, active windows and real contacts.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols);cases=[]
    combat=json.loads((out/'combat.json').read_text())['fighters'];ground=json.loads((out/'ground.json').read_text())['fighters']
    actions=(1,1,2,2,5,16,7,7,1,2,6,7)
    flags=('mk_no_block','mk_unthrowable','native_power','mk_damage_scale','mk_combo_hits','mk_react_blocks')
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def velocity(n,p,v):b=list(struct.unpack('<ii',raw(n,8)));b[p]=v;scene.write(n,struct.pack('<ii',*b))
    def vector(n,p):return struct.unpack('<ii',raw(n,8))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def setup(f,p,mirror,kind,mode,cpu=False):
        reset(f,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))*65536+10001;points[1-p]=points[p]+(-160 if mirror else 160)*65536
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[p if mode&1 else 1-p])
        pair('mk_action',p,actions[kind]);pair('mk_strike_kind',p,kind);pair('mk_skill_step',p,mode);pair('mk_skill_tick',p,combat[(1,2,3,5).index(f)]['normals'][kind]['startup_ticks']);pair('mk_hit_latched',p,1);pair('mk_button_mode',p,0)
        if cpu:scene.write('mk_game_mode',[0])
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        for kind in range(2,12):
            duck=kind in (6,7,11);r=combat[slot]['normals'][kind]
            for mode in range(3):
                for p in (0,1):
                    mirror=bool((kind+mode+p)&1);setup(f,p,mirror,kind,mode)
                    length=r['lengths'][mode];pair('mk_action_tick',p,length-1)
                    seeded=(1,1,4,2,3,4)
                    for n,v in zip(flags,seeded):pair(n,p,v)
                    speed=-0x12345 if mirror else 0x12345;velocity('mk_command_velocity',p,speed);velocity('mk_object_velocity',p,-speed)
                    field(p,32 if duck else 0)
                    assert val('mk_action',p)==actions[kind] and val('mk_action_tick',p)==length,(f,kind,mode,p,'normal final drawable field cleaned up early')
                    assert tuple(val(n,p) for n in flags)==seeded,(f,kind,mode,p,'flags/counters cleared before final mframew sleep ended')
                    assert vector('mk_command_velocity',p)==speed,'last drawable field ran stop_me'
                    assert word('mk_dispatch_pose',p)==r['streams'][mode][-1][0]&32767,'last native retraction picture'
                    # Switch closes precede the owner wake; HP remains ignored
                    # on this terminal wake even though its controller exits.
                    field(p,2|(32 if duck else 0))
                    assert not val('mk_action',p) and not any(val(n,p) for n in flags),(f,kind,mode,p,'back_to_normal or terminal input gate')
                    assert vector('mk_command_velocity',p)==(speed if duck else 0),'direct crouch return and reaction_exit stop_me differ'
                    assert word('mk_dispatch_pose',p)==r['streams'][mode][-1][0]&32767,'terminal return must retain exact final picture (including Sub crouch HK)'
                    if duck:assert val('mk_stance',p)==1 and val('mk_button_mode',p)==2,'JOYD3 must install duck vector and sleep without rise/stance transition'
                    field(p,1|(32 if duck else 0))
                    assert val('mk_action',p)==(7 if duck else 1),'first live close after terminal wake refused or delayed'
                    cases.append(dict(test='last sleep retains state; terminal wake clears flags; native direct-duck/standing return and next ordinary close',fighter=f,kind=kind,outcome=mode,player=p,mirror=mirror))
        # Released Down goes directly to JOY_BACK_UP on the terminal wake,
        # preserving external X velocity throughout its reverse animation.
        for kind in (6,7,11):
            for p in (0,1):
                mirror=bool(p);setup(f,p,mirror,kind,0);r=combat[slot]['normals'][kind];pair('mk_action_tick',p,r['lengths'][0]);pair('mk_no_block',p,1)
                speed=-0x12345 if mirror else 0x12345;velocity('mk_command_velocity',p,speed)
                field(p);rise=ground[slot]['states']['5']
                assert not val('mk_action',p) and val('mk_stance',p)==5 and val('mk_movement_step',p)==1,'released crouch must start rise on terminal wake'
                assert word('mk_dispatch_pose',p)==rise['poses'][0] and vector('mk_command_velocity',p)==speed,'JOY_BACK_UP must preserve external setter'
                for _ in range(rise['length']):field(p)
                assert not vector('mk_command_velocity',p),'rise reaction_exit must stop at its actual terminal wake'
                cases.append(dict(test='released crouch goes directly into rise and stops only on its terminal reaction_exit',fighter=f,kind=kind,player=p,mirror=mirror))
        # The native drone target adds four sleeps to crouch LK, without
        # shifting human-versus-human recovery or CPU actor recovery.
        for mode in range(3):
            setup(f,0,False,7,mode,cpu=True);r=combat[slot]['normals'][7];length=r['lengths'][mode]+4;pair('mk_action_tick',0,length-1)
            field(0,32);assert val('mk_action')==7 and val('mk_action_tick')==length,'CPU-target crouch LK final sleep'
            field(0,32);assert not val('mk_action') and val('mk_stance')==1,'CPU-target crouch LK terminal wake'
            cases.append(dict(test='crouch LK adds exactly four fields for drone target',fighter=f,outcome=mode))
        print(f'Native normal terminal sleep/direct return passed: {f}',flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'normal return stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
