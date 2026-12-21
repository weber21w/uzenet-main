"""Native oldest-close timestamps for three-direction commands on linked AVR.

Consumes real FIFO phases and physical direction bits. The oracle timestamps
accepted closes from the sampled55Hz signal, in MKOS switch order. The command is exercised separately by check_bike.py.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    s=Scene(api,symbols);out=Path(__file__).resolve().parents[1]/'build/actors';cases=[]
    c=next(c for c in json.loads((out/'specials.json').read_text())['commands'] if c['move']=='sonya-bike')
    assert c['window_ticks']==32 and c['facing_right']==[8,8,7] and c['implemented']
    third=symbols.get('mk_motion_third_age',symbols['walk_cache']+122)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def raw(n,c):return s.raw(n,c)
    def begin(p,mirror):
        reset(3,mirror);s.write('mk_no_repell',[255]);s.write('previous',bytes(4));s.write('previous2',bytes(4));s.write('motion_history',bytes(4));s.write('motion_age',[0,0]);s.write('motion_total',[0,0]);s.write('motion_last_age',[0,0]);api.command(f'WRITE_MEM SRAM {third&4095} 0 0');api.command(f'WRITE_MEM SRAM {(symbols["walk_cache"]+124)&4095} 165 90 165 90')
        return {'tick':0,'closes':[],'prev':0,'prev2':0,'fields':0,'phases':[]}
    def field(state,p,key):
        run('mk_input_ready');tick=raw('mk_input_tick',1)[0];state['tick']+=tick;state['fields']+=1;state['phases'].append(raw('mk_input_phase',1)[0]);close=key&~state['prev']&~state['prev2']
        # Only supported command windows matter; a stale queue prefix can
        # be discarded once even its newest direction is older than32.
        q=state['closes']
        if q and state['tick']-q[-1][1]>32:q.clear()
        for mask,code in ((16,4),(128,1),(32,2),(64,3)):
            if close&mask:q.append((code,state['tick']))
        state['prev2']=state['prev'];state['prev']=key;k=[0,0];k[p]=key;s.write('mk_input_raw',struct.pack('<HH',*k));run('mk_simulated')
        if len(q)>=3:
            expected=state['tick']-q[-3][1];actual=api.memory('SRAM',third&4095,2)[p]
            assert actual==expected,(p,key,state['fields'],expected,actual,'oldest-of-three sampled timestamp')
            history=struct.unpack('<HH',raw('motion_history',4))[p]&4095
            pattern=(q[-3][0]<<8)|(q[-2][0]<<4)|q[-1][0]
            assert history==pattern,(history,pattern,'three accepted closes lost ordering')
        assert raw('walk_cache',128)[124:128]==bytes((165,90,165,90)),'third age overwrote adjacent free cache bytes'
        return state['tick']-q[-3][1] if len(q)>=3 else None
    for p in (0,1):
        for mirror in (False,True):
            back=128 if mirror else 64
            for first_gap,second_gap in ((2,2),(2,9),(11,2),(18,11)):
                a=begin(p,mirror);field(a,p,back)
                for _ in range(first_gap):field(a,p,0)
                field(a,p,back)
                for _ in range(second_gap):field(a,p,0)
                age=field(a,p,32);seen=set()
                while age is not None and age<=33:
                    if age in (31,32,33):seen.add(age)
                    age=field(a,p,32)
                assert seen=={31,32,33},(p,mirror,first_gap,second_gap,'native32/33 boundary was not reached')
                cases.append(dict(test='three-close oldest age across native32/33 boundary',player=p,mirror=mirror,gaps=[first_gap,second_gap],fields=a['fields'],phases=sorted(set(a['phases']))))
            a=begin(p,mirror);field(a,p,16|128|32|64)
            for _ in range(20):field(a,p,0)
            cases.append(dict(test='same-sample direction closes share a timestamp and native switch order',player=p,mirror=mirror))
    return dict(passed=True,cases=cases,source='MOVES.C stick_look_lr checks tick minus oldest required queue entry; input samples retain MKSONY55Hz phase',bicycle_action_enabled=True)
