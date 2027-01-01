"""Eight complete CPU matches through normal gameplay, without forced damage."""
import struct
from native_fixture import Scene

def exercise(api,symbols,reset):
    assert symbols.get('mk_native_cpu_enabled')==0,'This fixture is for the playable adapted controller'
    s=Scene(api,symbols);cases=[]
    def val(n,count=1):return int.from_bytes(s.raw(n,count),'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def audio():
        values=[val('mk_audio_underflows'),val('audio_music_underruns'),*s.raw('audio_sfx_underruns',2)]
        assert values==[0,0,0,0],('natural match audio underflow',values)
        return values
    for index,fighter in enumerate((1,2,3,5,6,4,7,8)):
        if index:
            for _ in range(300):
                if val('mk_front_state')==1:break
                api.frames(4)
            else:raise AssertionError('Finished CPU match did not return to title')
            api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1');api.frames(30)
            api.command('SET_INPUT 0 8 120');run('mk_front_ready');api.command('CLEAR_INPUT 0');api.frames(3)
            api.command('SET_INPUT 0 256 120');run('mk_fight_ready');api.command('CLEAR_INPUT 0');api.frames(3)
        reset(fighter)
        for name in ('cpu_tick','cpu_plan','cpu_guard','cpu_seen','cpu_special_cooldown'):s.store(name,[0])
        s.store('cpu_random',[73]);s.store('mk_difficulty',[1]);s.store('mk_round_wins',[0,0]);s.store('mk_round_number',[0]);s.store('mk_match_done',[0]);s.store('mk_game_mode',[0])
        seen_damage=False;trace=[]
        for elapsed in range(120,8040,120):
            api.frames(120)
            damage=list(struct.unpack('<HH',s.raw('mk_damage',4)));wins=list(s.raw('mk_round_wins',2));done=val('mk_match_done')
            seen_damage=seen_damage or damage[0]>0
            trace.append(dict(fields=elapsed,damage=damage,wins=wins,round_state=val('mk_round_state'),front_state=val('mk_front_state'),cpu_action=s.raw('mk_action',2)[1],cpu_keys=val('mk_cpu_keys',2),audio_underflows=audio()))
            if done:
                assert seen_damage and wins[1]>=2 and wins[0]==0,('CPU did not win through ordinary attacks',fighter,trace)
                break
            assert elapsed<600 or seen_damage,('CPU failed to land an ordinary hit',fighter,trace)
        else:raise AssertionError(('CPU match did not finish',fighter,trace))
        cases.append(dict(fighter=fighter,match_fields=elapsed,wins=wins,samples=trace,forced_damage=False,physical_restart=index>0))
        print('Natural CPU match finished:',fighter,'fields',elapsed,'wins',wins,flush=True)
    return dict(passed=True,cases=cases,complete_matches=8,forced_damage=False,scope='All eight fighters win complete best-of-three matches against an idle human through ordinary FIFO-driven simulation and native move rules; physical title/selection restart between matches. This validates playable control flow, not original CPU strategy or every human-versus-CPU scenario.')
