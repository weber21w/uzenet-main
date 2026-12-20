"""Summarize independently replayed Jungle attempts without claiming NES parity."""
import argparse
import csv
import hashlib
import json
from collections import Counter
from pathlib import Path

R=Path(__file__).resolve().parents[1]
O=R/'build/jungle'
WEAPONS={0:'rifle',1:'M',2:'F',3:'S',4:'L'}

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('movie',type=Path)
    args=parser.parse_args()
    folder=O/('movie-'+args.movie.name)
    capture=json.loads((folder/'capture.json').read_text())
    replay=json.loads((folder/'avr-checks.json').read_text())
    image_sha=hashlib.sha256((R/'default/CONTRA.UZE').read_bytes()).hexdigest()
    source_sha=hashlib.sha256((R/'src/gameplay.c').read_bytes()).hexdigest()
    assert capture['passed'] and replay['passed']
    assert hashlib.sha256(args.movie.read_bytes()).hexdigest()==capture['movie_sha256']==replay['movie_sha256']
    assert hashlib.sha256((folder/'nes-trace.csv').read_bytes()).hexdigest()==capture['trace_sha256']==replay['trace_sha256']
    assert replay['uze_sha256']==image_sha and replay['gameplay_source_sha256']==source_sha
    rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader((folder/'nes-trace.csv').open())]
    supported={i:s for i,s in enumerate(capture['jungle_segments']) if s.get('native_replay_supported',True)}
    assert sorted(s['segment'] for s in replay['segments'])==sorted(supported)
    attempts=[]
    expected_weapons=set()
    actual_weapons=set()
    buttons=Counter()
    for result in replay['segments']:
        index=result['segment'];segment=supported[index]
        assert result['passed'] and result['input_frames']==segment['native_input_frames']
        assert result['movie_start_frame']==segment['native_start_frame'] and result['movie_end_frame']==segment['end']
        assert hashlib.sha256((folder/f'avr-{index}/CONTRA.UZE').read_bytes()).hexdigest()==image_sha
        selected=rows[result['movie_start_frame']:result['movie_end_frame']]
        inventory=sorted({r['weapon0'] for r in selected})
        expected_weapons.update(v&15 for v in inventory)
        actual_weapons.update(result['weapons'])
        for row in selected:
            pad=row['pad0']
            buttons['down_with_jump_fields']+=bool(pad&4 and pad&128)
            buttons['left_with_jump_fields']+=bool(pad&2 and pad&128)
            buttons['down_with_fire_fields']+=bool(pad&4 and pad&64)
            buttons['diagonal_fire_fields']+=bool(pad&3 and pad&12 and pad&64)
        differences={name:result[key] for name,key in (
            ('position','nes_first_position_difference'),('inventory','nes_first_weapon_difference'),
            ('life_state','nes_first_life_state_difference'))}
        first=min((v['movie_frame'] for v in differences.values() if v is not None),default=result['movie_end_frame'])
        attempts.append(dict(segment=index,players=result['players'],movie_start_frame=result['movie_start_frame'],
            input_frames=result['input_frames'],avr_host_states_compared=result['avr_host_steps'],
            loading_fields=result['loading_fields'],composition_checks=result['composition_checks'],
            timing=result['timing'],first_nes_differences=differences,
            consecutive_nes_position_inventory_life_matches=first-result['movie_start_frame'],
            first_native_game_over_frame=result['first_game_over_frame'],native_max_camera=result['max_camera'],
            reference_inventory_values=inventory,native_weapons_observed=[WEAPONS[w] for w in result['weapons']]))
    report=dict(status='native_regressions_passed_nes_differences_reported',native_regression_checks_passed=True,
        nes_gameplay_parity=False,movie=capture['movie'],movie_sha256=capture['movie_sha256'],
        trace_sha256=capture['trace_sha256'],uze_sha256=image_sha,gameplay_source_sha256=source_sha,
        movie_frame_indexing='zero-based',original_movie_frames=capture['frames'],
        native_jungle_input_frames=sum(s['input_frames'] for s in attempts),
        avr_host_states_compared=sum(s['avr_host_states_compared'] for s in attempts),
        composition_checks=sum(s['composition_checks'] for s in attempts),
        missed_draw_deadlines=[s['timing']['jungle_late_draws'] for s in attempts],attempts=attempts,
        reference_weapons_observed=[WEAPONS[w] for w in sorted(expected_weapons)],
        native_weapons_observed=[WEAPONS[w] for w in sorted(actual_weapons)],input_case_fields=dict(buttons),
        reference_weapon_pickups_not_reached_natively=[WEAPONS[w] for w in sorted(expected_weapons-actual_weapons)],
        later_levels_replayed_on_avr=False,hardware_tested=False,
        limitations=['AVR replay covers supported fresh-spawn Jungle attempts only.',
            'AVR/host state agreement and native pixel checks do not establish NES gameplay parity.',
            'Early native deaths and position differences limit coverage of later recorded combat and weapon pickups.',
            'Inputs after native Game Over are still applied, but do not exercise a live player.'])
    findings=folder/'findings.json'
    if findings.exists():
        details=json.loads(findings.read_text())
        assert details['movie_sha256']==capture['movie_sha256']
        if details['uze_sha256']==image_sha:
            report['confirmed_edge_cases']=details['cases']
            report['ram_reference']=details['ram_reference']
        else:
            # Keep historical witnesses attributed to the build actually measured.
            report['historical_findings']=dict(file='findings.json',
                uze_sha256=details['uze_sha256'],current_build_revalidated=False)
    (folder/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('status','native_jungle_input_frames','avr_host_states_compared','composition_checks','missed_draw_deadlines','reference_weapons_observed','native_weapons_observed')},indent=2))

if __name__=='__main__':main()
