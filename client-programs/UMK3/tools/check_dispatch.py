"""Native MKOS visitation, interrupt wakeup, and persistent object pictures."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from source_geometry import strike_geometry

def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols)
    combat=json.loads((out/'combat.json').read_text())['fighters'];reactions=json.loads((out/'reactions.json').read_text())['fighters'];ext=json.loads((out/'extended.json').read_text())['fighters'];movement=json.loads((out/'movement.json').read_text());throws=json.loads((out/'throws.json').read_text())['fighters'];cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(keys=(0,0)):
        run('mk_input_ready');scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def setup(f,p,mirror,first):
        reset(f,mirror);t=1-p;layout=[0,0];layout[p]=68 if mirror else 40;layout[t]=40 if mirror else 68
        scene.write('mk_x',layout);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[first]);return t
    def attack(slot,p,kind=0):
        pair('mk_action',p,1 if kind==0 else 5);pair('mk_strike_kind',p,kind);pair('mk_action_tick',p,combat[slot]['normals'][kind]['startup_ticks']);pair('mk_button_mode',p,0)
    def shot(slot,p,mirror,target,remote=False):
        rule=ext[slot]['strikes'][5];a,b,top,w,h,*_=strike_geometry(rule['box'],rule['flags'],0,0)
        pair('mk_projectile',p,(1,2,3,5)[slot]+1);pair('mk_projectile_age',p,10);pair('mk_projectile_flip',p,int(mirror))
        root=(scene.q16(target)>>16)+48;words('mk_projectile_x',p,root-(b if mirror else a)-w//2)
        words('mk_projectile_y',p,-1000 if remote else -reactions[slot]['ground']+47)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        for first in (0,1):
            for p in (0,1):
                for mirror in (False,True):
                    t=setup(f,p,mirror,first);attack(slot,0);attack(slot,1)
                    field()
                    assert word('mk_hits',first)==1 and word('mk_hits',1-first)==0,(f,first,mirror,'same-field attack interruption',word('mk_hits',0),word('mk_hits',1))
                    assert val('mk_reaction',1-first)==3 and not any(raw('mk_react_pending')),(f,first,'victim next visit')
                    cases.append(dict(test='first native fighter interrupts simultaneous active punch',fighter=f,first=first,attacker=p,mirror=mirror))
                    t=setup(f,p,mirror,first);attack(slot,p,4)
                    keys=[0,0];keys[t]=64 if mirror else 128
                    start=scene.q16(t);field(keys)
                    if p==first:
                        assert val('mk_reaction',t)==9 and not val('mk_react_pending',t)
                        assert struct.unpack('<hh',raw('mk_prop_y',4))[t]<0,'reaction flight did not integrate on its entry field'
                    else:
                        assert val('mk_reaction',t)==0 and val('mk_react_pending',t)==9,'fastxfer ran after victim already visited'
                        assert scene.q16(t)-start==movement['back_velocity']*(-1 if mirror else 1),(f,first,p,mirror,'queued reaction did not retain native backward walk velocity',scene.q16(t)-start,movement['back_velocity']*(-1 if mirror else 1))
                        assert struct.unpack('<hh',raw('mk_prop_y',4))[t]==0
                        field(keys);assert val('mk_reaction',t)==9 and val('mk_react_age',t)==0 and not val('mk_react_pending',t),'pending reaction did not run at next victim visit'
                    cases.append(dict(test='reaction starts only on victim visit; old velocity persists',fighter=f,first=first,attacker=p,mirror=mirror))
                    t=setup(f,p,mirror,first);shot(slot,p,mirror,t);field()
                    expected=255 if f==2 else 33
                    if p==first:
                        assert not val('mk_react_pending',t)
                        assert (val('mk_action',t)==14 and val('mk_stun',t)==156) if f==2 else val('mk_reaction',t)==expected
                    else:
                        assert val('mk_react_pending',t)==expected and val('mk_reaction',t)==0 and val('mk_action',t)!=14,(f,first,p,'projectile order')
                        field();assert not val('mk_react_pending',t)
                        assert (val('mk_action',t)==14 and val('mk_stun',t)==156) if f==2 else val('mk_reaction',t)==expected
                    cases.append(dict(test='projectile inserted immediately after owner; deferred ice/reaction',fighter=f,first=first,attacker=p,mirror=mirror))
                    t=setup(f,p,mirror,first)
                    frames=combat[slot]['normals'][2]['streams'][0]
                    age=next(i for i in range(1,len(frames)-2) if frames[i][0]!=frames[i-1][0])
                    pair('mk_action',t,2);pair('mk_strike_kind',t,2);pair('mk_action_tick',t,age);pair('mk_hit_latched',t,1);pair('mk_button_mode',t,0)
                    shot(slot,p,mirror,t,True);field()
                    expected=frames[age-1 if p==first else age][0]&32767
                    assert word('mk_collision_frame',t)==expected,(f,first,p,mirror,age,'actual object picture at probe',word('mk_collision_frame',t),expected)
                    cases.append(dict(test='hurt picture persists until victim process changes it',fighter=f,first=first,attacker=p,mirror=mirror,frame=expected))
                    t=setup(f,p,mirror,first);attack(slot,p)
                    pair('mk_stance',t,2);pair('mk_movement_step',t,9);pair('mk_movement_done',t,2);pair('mk_button_mode',t,0)
                    keys=[0,0];keys[t]=2048;field(keys)
                    blocked=15+combat[slot]['normals'][0]['block_reaction']
                    assert word('mk_blocks',t)==1 and word('mk_hits',p)==0
                    if p==first:assert val('mk_reaction',t)==blocked and val('mk_react_age',t)==0 and not val('mk_react_pending',t)
                    else:
                        assert val('mk_reaction',t)==0 and val('mk_react_pending',t)==blocked
                        field(keys);assert val('mk_reaction',t)==blocked and val('mk_react_age',t)==0 and not val('mk_react_pending',t)
                    cases.append(dict(test='blocked fastxfer also waits for victim visit',fighter=f,first=first,attacker=p,mirror=mirror))
                    t=setup(f,p,mirror,first)
                    layout=[0,0];layout[p]=60 if mirror else 40;layout[t]=40 if mirror else 60
                    scene.write('mk_x',layout);scene.face_players();keys=[0,0];keys[p]=1;field(keys)
                    assert val('mk_throw_owner')==p+1 and val('mk_throw_tick')==1,'throw fixture did not begin'
                    thrown=throws[slot][slot]
                    probe_age=next(i for i in range(1,thrown['release']) if (thrown['stream'][i][1]&32767)!=32767 and thrown['stream'][i][1]!=thrown['stream'][i-1][1])
                    while val('mk_throw_tick')<probe_age:field()
                    shot(slot,p,mirror,t,True);field()
                    expected=thrown['stream'][probe_age][1]&32767
                    assert word('mk_collision_frame',t)==expected,(f,p,first,mirror,'throw owner changed victim picture before projectile visit',word('mk_collision_frame',t),expected)
                    cases.append(dict(test='throw owner immediately updates the matched victim picture',fighter=f,first=first,attacker=p,mirror=mirror,frame=expected))
                    if f==2:
                        t=setup(f,p,mirror,first);pair('mk_action',t,14);pair('mk_stun',t,120);pair('mk_no_block',t,1);words('frozen_pose',t,0)
                        shot(slot,p,mirror,t);field()
                        assert val('mk_action',p)!=14,'reflected freeze ran after owner already visited'
                        if p==first:assert val('mk_action',t)!=14 and val('mk_react_pending',p)==255
                        else:assert val('mk_action',t)==14 and val('mk_react_pending',t)==255
                        field();assert val('mk_action',p)==14 and val('mk_stun',p)==156 and val('mk_action',t)!=14 and not any(raw('mk_react_pending'))
                        cases.append(dict(test='ice backfire schedules the other process without aging entry freeze',fighter=f,first=first,attacker=p,mirror=mirror))
        print(f'Native ordered process visits passed: {f}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'ordered dispatch stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
