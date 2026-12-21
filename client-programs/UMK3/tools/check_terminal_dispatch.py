"""Final-field contacts and fastxfer ownership of terminal wakes on AVR."""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset,wake=False):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols);cases=[]
    combat=json.loads((out/'combat.json').read_text())['fighters'];casts=json.loads((out/'casts.json').read_text())['fighters'];combos=json.loads((out/'combos.json').read_text())['fighters']
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def velocity(n,p,v):b=list(struct.unpack('<ii',raw(n,8)));b[p]=v;scene.write(n,struct.pack('<ii',*b))
    def vector(n,p):return struct.unpack('<ii',raw(n,8))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,camera=False):
        run('mk_input_ready');keys=[0,0];keys[p]=key;scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_camera_ready' if camera else 'mk_simulated')
    def setup(f,p,mirror,first,gap=160):
        reset(f,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))<<16;points[1-p]=points[p]+(-gap if mirror else gap)*65536
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[first])
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        # A later sweep polls raw Down+Block. M_NOBLOCK must still deny it
        # on the victim's final drawable normal field, in either visit order.
        for kind in (2,6,11,10):
            for p in (0,1):
                for mirror in (False,True):
                    for first in (p,1-p):
                        setup(f,p,mirror,first,40);t=1-p;r=combat[slot]['normals'][kind];sweep=combat[slot]['normals'][10]
                        pair('mk_action',p,2 if kind==2 else 6 if kind==10 else 7);pair('mk_strike_kind',p,kind);pair('mk_action_tick',p,r['lengths'][0]-(not wake));pair('mk_hit_latched',p,1);pair('mk_no_block',p,1);pair('mk_button_mode',p,0)
                        pair('mk_action',t,6);pair('mk_strike_kind',t,10);pair('mk_action_tick',t,sweep['startup_ticks']);pair('mk_button_mode',t,0)
                        field(p,2048|32)
                        blocked=wake and first==p
                        assert word('mk_hits',t)==(not blocked) and word('mk_blocks',p)==blocked,(f,kind,p,mirror,first,wake,'native return/guard must respect actual fighter visit order')
                        cases.append(dict(test='real sweep observes native no-block lifetime across final sleep and terminal wake',fighter=f,kind=kind,player=p,mirror=mirror,first=first,terminal_wake=wake))
        if wake:
            print(f'Native terminal-wake raw guard visit order passed: {f}',flush=True)
            continue
        # fastxfer replaces an eligible terminal wake. In particular bare
        # Ken must retain object flags and the previous actual velocity.
        for owner in ('normal','punch','cast','combo'):
            for p in (0,1):
                for mirror in (False,True):
                    setup(f,p,mirror,p)
                    if owner=='normal':action,kind,tick=2,2,combat[slot]['normals'][2]['lengths'][0]
                    elif owner=='punch':action,kind,tick=1,0,18
                    elif owner=='cast':action,kind,tick=11,0,casts[slot]['length']
                    else:
                        action,kind=19,8;node=combos[slot]['nodes'][0];tick=node['lengths'][0]
                        pair('mk_combo_node',p,0);pair('mk_combo_phase',p,2)
                    pair('mk_action',p,action);pair('mk_strike_kind',p,kind);pair('mk_action_tick',p,tick);pair('mk_hit_latched',p,1);pair('mk_no_block',p,1);pair('native_power',p,4);pair('mk_button_mode',p,0)
                    pair('react_edge',p,12);pair('mk_react_pending',p,178);speed=-0x23457 if mirror else 0x23457;velocity('mk_object_velocity',p,speed)
                    field(p,camera=True)
                    assert val('mk_reaction',p)==50 and val('native_power',p)==4 and val('mk_no_block',p)==1 and val('react_edge',p)&12==12,(f,owner,p,mirror,'terminal cleanup ran before pending fastxfer')
                    assert vector('mk_object_velocity',p)==speed,'pending bare Ken incorrectly ran reaction_exit stop_me'
                    run('mk_simulated')
                    cases.append(dict(test='bare Ken supersedes terminal owner wake and retains flags/actual velocity',fighter=f,owner=owner,player=p,mirror=mirror))
        print(f'Native last-field contact/terminal dispatch passed: {f}',flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'terminal dispatch stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
