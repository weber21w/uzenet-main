"""CPU reactions to real player attacks, per difficulty (MKDRONE d_beware).

Rates are sampled over spread-out random states; the ranges only guard the
intended ordering and rough size. MEASURE=1 prints rates for an older ROM.
"""
import os,random,struct
from native_fixture import Scene


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);measure=os.environ.get('MEASURE');rates={};trials=14
    def val(n,p=0):return scene.raw(n,p+1)[p]
    def word(n,p=0):return struct.unpack('<2H',scene.raw(n,4))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(key=0):run('mk_input_ready');scene.write('mk_input_raw',list(struct.pack('<2H',key,0)));run('mk_simulated')
    def attack(move,level,n,trace=None):
        f=1 if move=='jump-in' else 5
        reset(f);scene.write('mk_game_mode',[0]);scene.write('mk_difficulty',[level]);scene.write('cpu_random',[(n*73+level*31)&255])
        for name in ('cpu_seen','cpu_plan','cpu_guard'):
            if name in symbols:scene.write(name,[0])
        # Its own attack cadence decides whether the CPU is free to react.
        scene.write('cpu_tick',[(n*5+3)&15])
        # CpuRoll mixes in mk_game_ticks: pin it so code timing cannot reshuffle samples.
        scene.write('mk_game_ticks',list(struct.pack('<H',random.Random(f'{move} {level} {n}').randrange(65536))))
        scene.write('cpu_special_cooldown',[255])
        scene.write('mk_x',[44,60+(60 if move=='fireball' else 8)]);scene.face_players()
        if move=='sweep':
            script=[64]*3+[64|256]*3       # back + low kick
        elif move=='high kick':script=[512]*3
        elif move=='fireball':script=[128]*3+[0]*2+[128]*3+[0]+[128|2]*3
        elif move=='jump-in':script=[16|128]*4
        else:script=[32|256]*3
        result=dict(blocked=False,hit=False,low=False,uppercut=False)
        before=word('mk_hits',0)
        for k in range(70):
            field(script[k] if k<len(script) else 0)
            if trace is not None:trace.append((val('cpu_seen'),val('mk_action',1),val('mk_native_jump',0),k))
            if word('mk_blocks',1):result['blocked']=True
            if word('mk_hits',0)>before:result['hit']=True
            if val('mk_stance',1)==3:result['low']=True
            if val('mk_action',1)==5:result['uppercut']=True
            if result['hit'] or result['blocked'] or (result['uppercut'] and k>30):break
        return result
    for level in (0,1,2):
        for move in ('high kick','sweep','fireball','jump-in'):
            r=[attack(move,level,n) for n in range(trials)]
            rates[f'{level} {move}']={k:round(sum(x[k] for x in r)/trials,2) for k in r[0]}
            print(level,move,rates[f'{level} {move}'],flush=True)
    if not measure:
        average=[sum(rates[f'{n} {move}']['blocked'] for move in ('high kick','sweep','fireball'))/3 for n in (0,1,2)]
        print('average blocked by difficulty',[round(v,2) for v in average])
        assert average[0]<average[2] and .1<=average[0]<=.5 and average[2]>=.35,average
        assert rates['2 jump-in']['uppercut']>rates['0 jump-in']['uppercut'],'anti-air does not follow difficulty'
        # d_beware runs only from the drone's idle loops: a jump that starts
        # while the CPU is mid-attack is still new once it is free. Trial 0 at
        # the hardest level begins its own roundhouse before the jump.
        trace=[];attack('jump-in',2,0,trace)
        free=next(k for k,t in enumerate(trace) if not t[1])
        busy=[t for t in trace[:free] if t[2]]
        assert busy and all(t[0]==0 for t in busy),('CPU used up the jump while busy',trace[:free])
        assert any(t[0]==63 for t in trace[free:free+3]),('jump not noticed once the CPU was free',trace[free-1:free+3])
        # Human versus play never runs this code.
        reset(1);scene.write('mk_game_mode',[1]);scene.write('mk_x',[44,66]);scene.face_players()
        for k in range(30):
            field(512 if k<3 else 0);assert word('mk_cpu_keys')==0
    assert scene.raw('walk_missed',1)[0]==0
    return dict(passed=True,rates=rates)
