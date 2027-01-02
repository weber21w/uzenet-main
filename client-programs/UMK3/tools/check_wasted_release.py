"""Real pad-driven ground throws: source voice requests and dispatch timing."""
import json
from native_fixture import Scene
from native_picture import asset_dir
from source_wasted_audio import VOICE_BASE, audio


def exercise(api, symbols, reset):
    scene = Scene(api, symbols)
    roster = (1, 2, 3, 5, 6, 4, 7, 8)
    rules = json.loads((asset_dir()/'throws.json').read_text())['fighters']
    helper = [address for name, address in symbols.items() if name.startswith('WastedVoice')]
    assert len(helper) == 1
    cases = []

    def value(name, size=1):
        return int.from_bytes(scene.raw(name, size), 'little')

    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()

    def hits():
        return api.command(f'READ_PROFILE {helper[0]//2} 1')['samples'][0]['hits']

    for fighter in roster:
        for player in (0, 1):
            victim = 3 if fighter != 3 else 2
            target = 1-player
            reset(fighter)
            fighters = [fighter, fighter];fighters[target] = victim
            scene.store('mk_fighter', fighters);scene.store('mk_roster', fighters)
            scene.write('mk_x', [40, 64] if player == 0 else [64, 40])
            scene.face_players()
            scene.store('spiram_adpcm_sfx_active', [0, 0])
            api.command(f'SET_INPUT {player} 1 2000')
            for _ in range(12):
                run('mk_simulated')
                if value('mk_throw_owner') == player+1:
                    break
            else:
                raise AssertionError(('Native LP throw not entered', fighter, player))
            api.command(f'CLEAR_INPUT {player}')
            rule = rules[roster.index(fighter)][roster.index(victim)]
            expected_total = 2 if fighter == 4 else 1 if fighter in (6, 7, 8) else 0
            self_voice = fighter == 4
            observed = []
            api.command('PROFILE CLEAR');api.command('PROFILE ON')
            last = 0
            for field in range(rule['length']+8):
                tick = value('mk_throw_tick')
                pending = bool(value('throw_edge')&4)
                run('mk_simulated')
                count = hits();delta = count-last;last = count
                owner_first = value('mk_dispatch_first') == player
                release = tick == rule['release']
                expected = int(self_voice and release)
                if expected_total:
                    expected += int(pending or (release and owner_first))
                assert delta == expected, ('Native wasted callback timing', fighter, player, field, tick, pending, owner_first, delta, expected)
                if delta:
                    group = audio()['groups'][roster.index(victim)]
                    ids = list(scene.raw('audio_sfx_current', 2))
                    assert any(n in (VOICE_BASE+group*2, VOICE_BASE+group*2+1) for n in ids), ('Victim clip was not published', fighter, player, ids)
                    observed.append(dict(owner_tick=tick, requests=delta, clip_ids=ids))
                if not value('mk_throw_owner'):
                    break
            api.command('PROFILE OFF')
            assert last == expected_total, (fighter, player, last, expected_total)
            cases.append(dict(fighter=fighter, player=player, victim=victim, requests=last, events=observed))
            print('Native wasted release passed:', fighter, player, last, flush=True)
    return dict(passed=True, cases=cases, scope='16 real LP throws, all8 owners and both controllers. Source-silent original four remain silent; common-slam and both Cyrax callbacks follow owner/victim dispatch. Actual clip publication checked; Kano air-bounce and other reaction voices remain separate.')
