"""MKCOMBO COMB8 stop_him condition through actual AVR combo scans.

Probe native object transitions at the real scan entry, before a later actor
visit can change them. Restore those transient states after observing the gate;
complete graph/air-chain suites independently cover ordinary continuation.
"""
import hashlib,json,struct
from pathlib import Path
from check_air_grounding import CapScene,FIGHTERS
OUT=Path(__file__).resolve().parents[1]/'build/actors'


def begin_combo(s,reset,f,p,first,cpu,mirror):
    reset(f,mirror);s.write('mk_no_repell',[255]);s.write('mk_no_combos',[0]);s.write('mk_dispatch_first',[first]);base=s.camera()>>16
    points=[0,0];points[p]=(base+(210 if mirror else 100))*65536+10001;points[1-p]=points[p]+(-48 if mirror else 48)*65536;s.place_roots(points);s.face_players()
    keys=[0,0];keys[p]=2
    for _ in range(24):
        s.field(keys)
        if s.val('mk_action',p)==19:break
    else:raise AssertionError((f,p,first,'real close attack failed to enter combo'))
    assert s.val('mk_combo_phase',p)==1 and s.val('mk_action_tick',p)==1
    keys[p]=0
    while s.val('mk_action_tick',p)<4:s.field(keys)
    assert s.val('mk_combo_phase',p)==1
    if cpu:s.write('mk_game_mode',[0]);s.write('mk_difficulty',[2])
    else:keys[p]=2
    s.field(keys,stop='PsxComboInput')
    assert s.val('mk_action_tick',p)==4

def exercise(api,symbols,reset):
    s=CapScene(api,symbols,reset);cases=[]
    names=('ground','jump-floor','controlled-moving-floor','controlled-stopped-floor','reaction-moving-floor','reaction-landed-floor','released-throw-floor','held-throw-floor','fraction-only','controlled-above')
    stopped=(True,False,False,True,False,True,False,True,True,False)
    old='mk_combo_human_ground_checked' not in symbols
    if old:
        # Inspected baseline disassembly: shared epilogue follows both stop
        # branches, after every combo-choice store and before any actor visit.
        baseline=(OUT.parent/'after-native-height/UMK3.UZE').read_bytes()
        assert hashlib.sha256(baseline).hexdigest()=='94ac07b777d67fd369bfbb33266a08e3a685ba83a8dd0011cd91b276f54dac12'
        assert symbols['PsxComboInput']==0x4aa8 and baseline[512+0x4e02:512+0x4e0a]==bytes.fromhex('29 96 e2 e1 0c 94 3b 77')
    def stop(cpu):
        if old:api.command('STEP_INTO');api.command('RUN_TO '+str(0x4e02//2));api.wait()
        else:s.run('mk_combo_'+('cpu' if cpu else 'human')+'_ground_checked')
    def vector(n,p,v):b=list(struct.unpack('<ii',s.raw(n,8)));b[p]=v;s.write(n,struct.pack('<ii',*b))
    def velocity(n,p):return struct.unpack('<ii',s.raw(n,8))[p]
    fields={'mk_action':2,'mk_native_jump':2,'mk_native_y':2,'mk_stance':2,'mk_movement_step':2,'mk_jump_fields':2,'mk_prop_y':4,'mk_jump_height':2,'mk_launch_height':2,'mk_reaction':2,'mk_react_age':2,'mk_jump_fraction':4,'prop_frame':32,'react_rule':16,'mk_throw_owner':1,'throw_edge':1,'mk_throw_victim_tick':1,'throw_rule':15,'react_edge':2,'mk_command_velocity':8,'mk_object_velocity':8,'native_velocity':8}
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for a,f in enumerate(FIGHTERS):
        for cpu,p in ((False,0),(False,1),(True,1)):
            for first in (p,1-p):
                for kind,name in enumerate(names):
                    t=1-p;begin_combo(s,reset,f,p,first,cpu,bool((a+p+kind)&1))
                    saved={n:s.raw(n,c) for n,c in fields.items()}
                    for n in ('mk_action','mk_native_jump','mk_native_y','mk_stance','mk_jump_height','mk_launch_height','mk_reaction'):s.pair(n,t,0)
                    s.words('mk_prop_y',t,0);s.words('mk_jump_fraction',t,65535 if kind==8 else 12345);s.write('mk_throw_owner',[0]);s.pair('react_edge',t,12)
                    if kind==1:s.pair('mk_native_jump',t,1);s.pair('mk_stance',t,4);s.pair('mk_movement_step',t,10);s.pair('mk_jump_fields',t,40)
                    elif kind in (2,3,9):
                        s.pair('mk_action',t,12);b=bytearray(s.raw('prop_frame',32));struct.pack_into('<H',b,t*16+14,0x8000 if kind==2 else 0);s.write('prop_frame',b)
                        if kind==9:s.words('mk_prop_y',t,-1)
                    elif kind in (4,5):
                        s.pair('mk_action',t,4);s.pair('mk_reaction',t,14);s.pair('mk_react_age',t,0 if kind==4 else 128);b=bytearray(s.raw('react_rule',16));b[t*8+5]=128;s.write('react_rule',b)
                    elif kind in (6,7):
                        s.pair('mk_action',t,17);s.write('mk_throw_owner',[p+1]);s.write('throw_edge',[8 if kind==6 else 0]);s.write('mk_throw_victim_tick',[19]);b=bytearray(s.raw('throw_rule',15));b[9]=20;s.write('throw_rule',b)
                    seed={'mk_command_velocity':0x12345,'mk_object_velocity':-0x23456,'native_velocity':0x34567}
                    for n,v in seed.items():vector(n,t,v)
                    stop(cpu)
                    assert s.val('mk_combo_phase',p)==2 and s.val('mk_action_tick',p)==0,'actual combo scan did not select the next animation'
                    assert s.val('react_edge',t)==(13 if stopped[kind] else 12),(f,p,cpu,first,name,'COMB8 stop must test integer Y OR vertical velocity')
                    for n,v in seed.items():assert velocity(n,t)==(0 if stopped[kind] else v),(f,p,cpu,first,name,n,'wrong stop_him velocity')
                    for n,b in saved.items():s.write(n,b)
                    s.run('mk_simulated')
                    cases.append(dict(test='successful native combo scan conditionally stops victim',fighter=f,player=p,cpu=cpu,first=first,state=name,stopped=stopped[kind]))
        print(f'Native COMB8 Y/velocity stop gate passed: {f}',flush=True)
    assert s.raw('__bss_end',16)==bytes([165])*16,'COMB8 stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)


def exercise_flight(api,symbols,reset):
    """Retain native floor-height flight state through real subsequent physics."""
    s=CapScene(api,symbols,reset);cases=[]
    def vector(n,p,v):b=list(struct.unpack('<ii',s.raw(n,8)));b[p]=v;s.write(n,struct.pack('<ii',*b))
    for a,f in enumerate(FIGHTERS):
        for cpu,p in ((False,0),(False,1),(True,1)):
            for first in (p,1-p):
                t=1-p;mirror=bool((a+p+first)&1);begin_combo(s,reset,f,p,first,cpu,mirror)
                # A source flight can begin with integer Y still at p_ganiy.
                # Keep it live across COMB8 and the next process/physics wake.
                for n in ('mk_action','mk_reaction','mk_guard_stun','mk_native_y','mk_jump_height','mk_launch_height','mk_movement_step','mk_movement_done'):s.pair(n,t,0)
                s.pair('mk_native_jump',t,1);s.pair('mk_stance',t,4);s.pair('mk_jump_fields',t,40);s.pair('jump_dx',t,0);s.words('mk_jump_fraction',t,0);s.words('native_jump_saved',t,0);s.pair('react_edge',t,0)
                v=-0x12345 if mirror else 0x12345
                for n in ('mk_command_velocity','mk_object_velocity','native_velocity'):vector(n,t,v)
                s.run('mk_combo_'+('cpu' if cpu else 'human')+'_ground_checked')
                assert not(s.val('react_edge',t)&1)
                # Separate actors before continuing so this tests stop/flight
                # rather than a new collision from the chosen combo attack.
                roots=[s.q16(0),s.q16(1)];roots[t]=roots[p]+(-160 if mirror else 160)*65536;s.place_roots(roots);x=s.q16(t)
                if cpu:s.write('mk_game_mode',[1]) # prevent a fresh drone close from interrupting the probe
                s.run('mk_simulated')
                assert s.q16(t)-x==v,(f,p,first,cpu,'COMB8 changed first flight integration')
                x=s.q16(t);s.field([0,0]);assert s.q16(t)-x==v,(f,p,first,cpu,'COMB8 stop leaked into next flight wake')
                assert s.val('mk_native_jump',t) and s.val('mk_native_y',t)&128,'victim did not continue native upward flight'
                for n in ('mk_command_velocity','mk_object_velocity'):assert struct.unpack('<ii',s.raw(n,8))[t]==v
                cases.append(dict(test='floor-height native flight retains horizontal velocity for two physical fields',fighter=f,player=p,first=first,cpu=cpu,velocity=v))
        print(f'Native COMB8 live flight integration passed: {f}',flush=True)
    return dict(passed=True,cases=cases)
