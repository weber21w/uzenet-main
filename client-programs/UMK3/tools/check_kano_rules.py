"""UMK3 Kano roll cooldown and native sweep action-versus-SD boundaries."""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[];out=Path(__file__).resolve().parents[1]/'build/actors'
    cast=json.loads((out/'casts.json').read_text())['fighters'][0]
    sweep=json.loads((out/'combat.json').read_text())['fighters'][0]['normals'][10]
    start=sweep['startup_ticks'];stamp_at=cast['umk3_zap_timestamp_field']
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def ready():run('mk_input_ready')
    def simulate(p,key=0):keys=[0,0];keys[p]=key;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def field(p,key=0):ready();simulate(p,key)
    def setup(f,p):
        reset(f);s.write('mk_round_wins',[0,0]);s.write('mk_match_done',[0]);s.write('mk_no_combos',[1]);s.write('mk_no_repell',[255])
        base=s.camera()>>16;s.place_roots([(base+60)<<16,(base+250)<<16]);s.face_players()
    def release(p,zap_age):
        clock=word('mk_input_clock');words('mk_lk_stamp',p,clock-81);words('mk_zap_stamp',p,0 if zap_age is None else clock-zap_age);words('previous',p,2048)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
        for age,accepted in ((0,False),(64,False),(65,True),(None,True)):
            setup(1,p);ready();release(p,age);simulate(p)
            assert (word('mk_input_clock')-word('mk_lk_stamp',p))&65535==81,'fixture did not provide legal81-tick release'
            assert (val('mk_action',p)==12)==accepted,(p,age,'UMK3 roll l_zap strict64-tick gate')
            cases.append(dict(test='UMK3 roll knife cooldown64 refuses65 accepts, zero stamp sentinel permits',player=p,zap_age=age))
        for f in (1,3):
            for outcome in (0,1,2):
                for age in (start,start+1,start+6,start+7):
                    setup(f,p);t=1-p;ready()
                    pair('mk_action',t,6);pair('mk_strike_kind',t,10);pair('mk_action_tick',t,age);pair('mk_skill_step',t,outcome);pair('mk_skill_tick',t,start);pair('mk_hit_latched',t,int(bool(outcome)))
                    sd=age>start+sweep['holds'][outcome]
                    if f==1:release(p,None);key=0;expected=sd
                    else:key=32|1|2048;expected=not sd
                    simulate(p,key)
                    actual=val('mk_action',p)==12 and (f==1 or val('mk_strike_kind',p)==14)
                    assert actual==expected,(f,p,outcome,age,sd,'source ACT_SWEEP versus ACT_SWEEP_SD predicate')
                    cases.append(dict(test='native sweep action includes hit/block six-sleep hold before SD',fighter=f,player=p,outcome=outcome,age=age,sitting_duck=sd))
        setup(1,p);ready()
        words('motion_history',p,0x23 if p==0 else 0x21);pair('motion_age',p,24);pair('motion_total',p,0);simulate(p,2)
        assert val('mk_action',p)==11,'physical HP did not choose native knife cast'
        for age in range(stamp_at+1):
            if age:field(p)
            expected=word('mk_input_clock') if age==stamp_at else 0
            assert word('mk_zap_stamp',p)==expected,(p,age,'UMK3 update_tsl must follow the four-field follow-through')
        cases.append(dict(test='UMK3 knife timestamp recorded at exact native follow-through completion',player=p,field=stamp_at))
    assert raw('__bss_end',16)==bytes([165])*16,'Kano rule stack guard overwritten'
    return dict(passed=True,cases=cases)
