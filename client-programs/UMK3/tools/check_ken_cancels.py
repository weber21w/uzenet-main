"""MKUTIL fastxfer versus takeover_him, MOVES special_xfer on the AVR.

Real corner juggle punches reach r_airpunch -> avoid_corner_trap -> fastxfer.
Grounded repeated punches reach ccp3 -> takeover_him (sets PM_REACTING).
Ordinary buttons remain disabled; the independent special gate is retained.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);cases=[];fighters=(1,2,3,5)
    rules=json.loads((Path(__file__).resolve().parents[1]/'build/actors/reactions.json').read_text())['fighters']
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def layout(f,p,mirror,first,gap=60):
        reset(f,mirror);r=scene.limits();scene.set_camera(r['left' if mirror else 'right']<<16)
        wall=r['player_left' if mirror else 'player_right'];points=[0,0];points[1-p]=(wall<<16)+10001;points[p]=points[1-p]+(gap if mirror else -gap)*65536
        scene.place_roots(points);scene.face_players();scene.write('mk_dispatch_first',[first]);scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1])
    def start(f,p,mirror,first,kind='juggle',before_callback=False):
        layout(f,p,mirror,first);t=1-p
        pair('mk_action',t,14);pair('mk_stun',t,250);words('frozen_pose',t,word('mk_dispatch_pose',t));pair('mk_no_block',t,1)
        words('mk_prop_y',t,-20 if kind=='juggle' else 0);pair('mk_launch_height',t,13 if kind=='juggle' else 0)
        pair('mk_combo_hits',t,1 if kind=='juggle' else 0);pair('mk_react_blocks',t,5 if kind=='takeover' else 0)
        key=(128 if mirror else 64)|512 if kind=='kick' else 2
        for n in range(22):
            field(p,key if not n else 0)
            if before_callback and val('mk_react_pending',t)==11:return
            if val('mk_react_pending',p) in (178,142) or val('mk_reaction',p) in (50,14):break
        else:raise AssertionError((f,p,mirror,first,kind,'real corner contact did not transfer attacker',list(raw('mk_action')),list(raw('mk_reaction')),list(raw('mk_combo_hits'))))
        if kind=='juggle':assert val('mk_reaction',t)==11,'fixture must reach r_airpunch, not ccp3'
        return val('mk_react_pending',p)!=0
    def seek(p,phase):
        if phase=='pending':assert val('mk_react_pending',p)==178;return
        if val('mk_react_pending',p):field(p)
        assert val('mk_reaction',p)==50
        for _ in range(30):
            if phase=='hold' and val('mk_react_age',p)>=5:return
            if phase=='damping' and val('mk_react_age',p)>=11:return
            if phase=='dog' and val('react_edge',p)&2:return
            field(p)
        raise AssertionError(('Ken phase not reached',phase,list(raw('mk_reaction')),list(raw('mk_react_age'))))
    def command(f,p,mirror):
        h=0x23 if f==1 else 0x11 if f==5 else 0x21
        if mirror:h^=(h&0x11)<<1
        words('motion_history',p,h);pair('motion_age',p,20);pair('motion_total',p,2);pair('motion_last_age',p,0)
        # MOVES.C rejects Sub-Zero's ice once the target has taken two hits.
        # Keep that separate rule from deciding these process-gate cases.
        if f==2 and val('mk_combo_hits',1-p)>=2:pair('mk_combo_hits',1-p,1)
        # Preserve the matched command's facing even after separation.
        assert (scene.q16(1-p)>scene.q16(p))!=mirror
        return 2 if f in (1,5) else 1
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for f in fighters:
        for p in (0,1):
            for mirror in (False,True):
                for first in (1-p,p):
                    start(f,p,mirror,1-p,before_callback=True)
                    scene.write('mk_dispatch_first',[first]);field(p,command(f,p,mirror))
                    if first!=p:
                        assert val('mk_reaction',p)==50 and val('mk_action',p)!=11,'later corner fastxfer must supersede the earlier switch-selected special'
                        assert not val('react_edge',p)&8,'unvisited special must not acquire PM_SPECIAL'
                    else:
                        assert val('mk_action',p)==11 and val('mk_react_pending',p)==178,'later victim callback must queue Ken after special setup'
                        assert val('react_edge',p)&8,'Ken must retain PM_SPECIAL once setup already ran'
                        field(p);assert val('mk_reaction',p)==50 and val('react_edge',p)&8
                    cases.append(dict(test='new corner fastxfer supersedes switch selection in actual visit order',fighter=f,player=p,mirror=mirror,first=first))
    print('Native Ken switch/actor priority passed: 32 cases',flush=True)
    for f in fighters:
        for p in (0,1):
            for mirror in (False,True):
                for first in (p,1-p):
                    for phase in ('pending','hold','damping','dog'):
                        if phase=='pending' and first!=p:continue
                        start(f,p,mirror,first);seek(p,phase);field(p,command(f,p,mirror))
                        assert val('mk_action',p)==11 and not val('mk_reaction',p) and not val('mk_react_pending',p),(f,p,mirror,first,phase,'fastxfer of ordinary punch incorrectly blocks special')
                        assert not val('react_edge',p)&12,'special did not clear retained Ken flags'
                        cases.append(dict(test='real corner juggle punch retains special eligibility',fighter=f,player=p,mirror=mirror,first=first,phase=phase))
                for kind in ('takeover','kick'):
                    start(f,p,mirror,p,kind);seek(p,'hold');field(p,command(f,p,mirror))
                    assert val('mk_reaction',p)==50 and val('mk_action',p)!=11,(kind,'PM_REACTING/PM_SPECIAL gate was lost')
                    cases.append(dict(test='takeover or init_special retains special lock',fighter=f,player=p,mirror=mirror,kind=kind))
                for pending in (1,255):
                    start(f,p,mirror,p);seek(p,'hold');pair('mk_react_pending',p,pending);field(p,command(f,p,mirror))
                    assert val('mk_action',p)!=11 and not val('react_edge',p)&12,'new reaction/freeze did not supersede Ken eligibility'
                    field(p,command(f,p,mirror));assert val('mk_action',p)!=11
                    cases.append(dict(test='new hit or freeze overrides retained eligibility before next visit',fighter=f,player=p,mirror=mirror,pending=pending))
                start(f,p,mirror,p);seek(p,'hold');age=val('mk_react_age',p);field(p,512)
                assert val('mk_reaction',p)==50 and val('mk_react_age',p)==age+1,'Ken erroneously enabled ordinary buttons'
                for _ in range(80):
                    field(p)
                    if not val('mk_reaction',p):break
                else:raise AssertionError('Ken never recovered')
                assert not val('react_edge',p)&12,'normal recovery leaked retained flags'
                cases.append(dict(test='ordinary buttons stay disabled and recovery clears flags',fighter=f,player=p,mirror=mirror))
        print(f'Native Ken special gates passed: {f}',flush=True)
    # A direct transfer of an ordinary airborne process retains no PM_SPECIAL.
    # Restricted ground commands still reject it until flight has landed.
    for f in fighters:
        for p in (0,1):
            for mirror in (False,True):
                def air_ken():
                    layout(f,p,mirror,p,120);field(p,16);field(p,512)
                    assert val('mk_action',p)==9,'fixture must retain ordinary air_strike flags'
                    scene.write('corner_transfer',[1<<p]);field(p)
                    assert val('mk_react_pending',p)==142
                    field(p);assert val('mk_reaction',p)==14
                air_ken()
                if f==5:
                    # Liu's FF+HP has its own airborne program; the retained
                    # live special gate must let exactly that one start.
                    field(p,command(f,p,mirror))
                    assert val('mk_action',p)==11 and val('mk_strike_kind',p)==16 and not val('mk_reaction',p),'airborne Ken rejected the air-enabled fireball'
                    cases.append(dict(test='air-enabled special leaves ordinary airborne Ken',fighter=f,player=p,mirror=mirror))
                    air_ken();before=scene.q16(p);field(p)
                    assert val('mk_reaction',p)==14 and scene.q16(p)!=before,'airborne Ken lost flight motion'
                else:
                    before=scene.q16(p);field(p,command(f,p,mirror))
                    assert val('mk_reaction',p)==14 and scene.q16(p)!=before,'airborne Ken lost flight motion or accepted a ground command'
                r=rules[fighters.index(f)]['reactions'][26];pair('mk_react_age',p,r['landing']-1);words('mk_prop_y',p,0);pair('mk_launch_height',p,0)
                field(p);assert val('mk_react_age',p)==r['landing']
                field(p);field(p,command(f,p,mirror))
                assert val('mk_action',p)==11 and not val('mk_reaction',p),'ordinary air Ken must permit grounded special after landing, before getup'
                cases.append(dict(test='airborne restriction and live request survive direct Ken; ground cancel opens on landing',fighter=f,player=p,mirror=mirror))
    assert raw('__bss_end',16)==bytes([165])*16,'Ken gate stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
