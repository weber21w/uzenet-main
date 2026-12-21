"""Check victim collision positions before physics and rendered positions after it.

The oracle integrates MKREACT flight velocities directly, independently of the
exported motion rows consumed by the game. Contacts use real normal strikes;
a harmless, vertically remote projectile probes the victim's collision root.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols)
    combat=json.loads((out/'combat.json').read_text())['fighters']
    reactions=json.loads((out/'reactions.json').read_text())['fighters'];cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):
        b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def signed(n,p=0):return struct.unpack('<hh',raw(n,4))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(t,probe=False):
        run('mk_input_ready');scene.write('mk_input_raw',[0]*4)
        if probe:
            p=1-t
            scene.write('mk_projectile',[0,0]);scene.write('mk_projectile_age',[10,10]);scene.write('mk_projectile_flip',[0,0])
            pair('mk_projectile',p,val('mk_fighter',p)+1)
            words('mk_projectile_x',p,(scene.camera()>>16)+160);words('mk_projectile_y',p,-1000)
        run('mk_simulated')
    def audio_check(label):
        counters=list(raw('audio_sfx_underruns'))+[raw('audio_music_underruns',1)[0],raw('mk_audio_underflows',1)[0]]
        assert not any(counters),(label,'audio producer starvation',counters,{n:list(raw(n,c)) for n,c in [('audio_music_head',1),('audio_music_tail',1),('audio_sfx_head',2),('audio_sfx_tail',2),('walk_busy',1)]})
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        for t in (0,1):
            for mirror in (False,True):
                for mode in ('uppercut','roundhouse','air_hit','thaw'):
                    p=1-t;reset(f,mirror);audio_check((f,t,mirror,mode,'reset'))
                    layout=[0,0];layout[p]=65 if mirror else 40;layout[t]=40 if mirror else 65
                    scene.write('mk_x',layout);scene.face_players();scene.write('mk_dispatch_first',[p]);scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1])
                    fraction=65432 if (t+mirror)%2 else 0;words('mk_jump_fraction',t,fraction)
                    if mode in ('air_hit','thaw'):
                        pair('mk_action',t,14);pair('mk_stun',t,1 if mode=='thaw' else 250)
                        pair('mk_launch_height',t,22 if mode=='thaw' else 30)
                        if mode=='thaw':words('mk_prop_y',t,-33)
                    if mode!='thaw':
                        kind=4 if mode=='uppercut' else 5 if mode=='roundhouse' else 2
                        pair('mk_action',p,5 if kind==4 else 16 if kind==5 else 2)
                        pair('mk_strike_kind',p,kind);pair('mk_action_tick',p,combat[slot]['normals'][kind]['startup_ticks']);pair('mk_button_mode',p,0)
                    field(t)
                    expected_kind={'uppercut':8,'roundhouse':12,'air_hit':13,'thaw':39}[mode]
                    assert val('mk_reaction',t)==expected_kind+1,(f,t,mirror,mode,'reaction',val('mk_reaction',t))
                    assert val('mk_react_age',t)==0,(mode,'entry age')
                    rule=reactions[slot]['reactions'][expected_kind*2]
                    assert rule['flight']==reactions[slot]['reactions'][expected_kind*2+1]['flight']
                    origin=struct.unpack('<ii',api.memory('SRAM',(symbols['walk_cache']&4095)+244,8))[t]
                    _,vy,g=rule['flight'];landing=rule['landing'];checked=0;rendered=False
                    ground=reactions[slot]['ground']
                    def post(n):return origin+(n+1)*vy+g*(n+1)*(n+2)//2
                    assert signed('mk_prop_y',t)==post(0)//65536 and int.from_bytes(raw('mk_jump_fraction',4)[t*2:t*2+2],'little')==post(0)&65535,(mode,'first physics')
                    previous=post(0);last_age=0
                    for n in range(1,128):
                        field(t,True);age=val('mk_react_age',t)
                        root=struct.unpack('<4h',raw('mk_collision_root',8))[t*2+1]
                        if previous//65536>=0:
                            # The probe belongs to the earlier owner process: it still sees
                            # the overshot object before the victim runs ground_player.
                            assert age==landing and root==-ground+previous//65536 and signed('mk_prop_y',t)==0,(f,t,mirror,mode,n,'landing',age,root,signed('mk_prop_y',t))
                            assert int.from_bytes(raw('mk_jump_fraction',4)[t*2:t*2+2],'little')==previous&65535,(mode,'landing fraction')
                            break
                        assert age==last_age+1 and root==-ground+previous//65536,(f,t,mirror,mode,n,'collision root',age,root,-ground+previous//65536)
                        expected=post(age)
                        assert signed('mk_prop_y',t)==expected//65536 and int.from_bytes(raw('mk_jump_fraction',4)[t*2:t*2+2],'little')==expected&65535,(f,t,mirror,mode,n,'physics',signed('mk_prop_y',t),expected//65536)
                        checked+=1;previous=expected;last_age=age
                        if n==5:
                            drawn=scene.capture()
                            # Logic keeps running while the captured image is drawn.
                            last_age=val('mk_react_age',t);previous=post(last_age)
                            assert signed('mk_prop_y',t)==previous//65536
                            height=max(0,-drawn.signed('mk_prop_y',t)*2//3)
                            assert val('mk_draw_air',t)==height,(mode,'render elevation',val('mk_draw_air',t),height)
                            rendered=True
                    else:raise AssertionError((mode,'never landed'))
                    audio_check((f,t,mirror,mode,'reaction complete'))
                    cases.append(dict(fighter=f,victim=t,mirror=mirror,reaction=mode,fraction=fraction,flight_fields=checked,rendered=rendered))
        print(f'Native reaction pre-contact/post-physics positions passed: {f}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'reaction stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
