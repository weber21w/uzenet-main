"""Qualify the spread-shot correction without relabeling historical evidence."""
import collections
import hashlib
import json
import shutil
import struct
import zlib
from pathlib import Path

R = Path(__file__).resolve().parents[1]
O = R / 'build/jungle'


def load(name):
    return json.loads((O / (name + '.json')).read_text())


def save(name, value):
    (O / (name + '.json')).write_text(json.dumps(value, indent=2) + '\n')


def main():
    build = load('build')
    sha = build['uze_sha256']
    source_sha = hashlib.sha256((R / 'src/gameplay.c').read_bytes()).hexdigest()
    uze = (R / 'default/CONTRA.UZE').read_bytes()
    program = (O / 'CONTRA.bin').read_bytes()
    assert hashlib.sha256(uze).hexdigest() == sha
    assert uze == (O / 'CONTRA.UZE').read_bytes()
    assert uze[61952:] == (O / 'CONTRA.DAT').read_bytes()
    assert len(uze) == build['uze_bytes'] == 61952 + build['asset_bytes']
    assert len(program) <= 61440 and uze[512:512 + len(program)] == program
    assert uze[512 + len(program):61952] == b'\xff' * (61440 - len(program))
    assert struct.unpack_from('<I', uze, 334)[0] == zlib.crc32(program) & 0xffffffff
    assert struct.unpack_from('<I', uze, 405)[0] == build['asset_bytes']
    names = ['spread-network-checks', 'checks', 'baked-tile-checks',
             'projectile-checks', 'network-raster-checks',
             'network-desync-checks', 'source-reproduction']
    records = {name: load(name) for name in names}
    for name, record in records.items():
        assert record['passed'] and record['uze_sha256'] == sha, name
    for name in ('spread-core-checks', 'movie-fix-core-checks',
                 'test2-fix-core-checks', 'collision-core-checks'):
        record = load(name)
        assert record['passed'] and record['gameplay_source_sha256'] == source_sha
    net = records['spread-network-checks']
    previous = load('pre-spread-fixes/network-game-checks')
    assert net['matched_game_steps'] == previous['matched_game_steps'] == 3800
    assert net['full_jungle_clear'] and not net['stream_underflows']
    assert net['final_game'] == previous['final_game']
    misses = [v['jungle_late_draws'] for v in net['timing']]
    assert misses == [0, 0]
    for timing in net['timing']:
        assert timing['audio_underruns'] == timing['pcm_underruns'] == timing['video_misses'] == 0
    new_inputs = load('spread-fixes-network/inputs')
    old_inputs = load('zero-tile-cache/inputs')
    assert all(a[:3800] == b[:3800] for a, b in zip(new_inputs, old_inputs))
    assert (O / 'jungle-coop-route.json').read_bytes() == (O / 'pre-zero-test2/jungle-coop-route.json').read_bytes()
    negative = records['network-desync-checks']
    assert all(negative['desync_detected']) and all(negative['returned_to_menu'])
    current = (R / 'src/avr/runtime.s').read_text()
    old = (O / 'pre-spread-fixes/src/avr/runtime.s').read_text()
    def deadline(source):
        start = source.index('\tlds r24,jungle_transition\t')
        return source[start:source.index('JunglePresented:', start)]
    assert deadline(current) == deadline(old)
    unchanged = ['src/avr/audio.s', 'src/audio/2a03_inline.s',
                 'src/avr/projectiles.s', 'src/avr/network.s']
    for name in unchanged:
        assert (R / name).read_bytes() == (O / 'pre-spread-fixes' / name).read_bytes()
    assembly = load('assembly-inputs')
    assert assembly['uze_sha256'] == sha and assembly['c_translation_units'] == 0
    assert len(assembly['translation_units']) == 17
    for unit in assembly['translation_units']:
        assert hashlib.sha256((R / unit['source']).read_bytes()).hexdigest() == unit['source_sha256']
    traces = []
    for peer in range(2):
        rows = [json.loads(line) for line in (O / f'spread-fixes-network/draw-trace-{peer}.jsonl').read_text().splitlines()]
        observed = []
        for row in rows[1:]:
            raw = bytes.fromhex(row['hex'])
            observed.append(tuple(int.from_bytes(raw[i:i+2], 'little') for i in range(0, 6, 2)))
        assert all(late == 0 for field, last, late in observed)
        intervals = [b[1] - a[1] for a, b in zip(observed, observed[1:]) if a[1]]
        assert max(intervals) <= 2
        traces.append(dict(peer=peer, completed_compositions=len(observed),
                           presentation_field_intervals=dict(collections.Counter(intervals))))
    movies = {}
    for name in ('test', 'test2'):
        replay = load('movie-' + name + '/avr-checks')
        summary = load('movie-' + name + '/verification')
        assert replay['passed'] and replay['uze_sha256'] == summary['uze_sha256'] == sha
        assert replay['gameplay_source_sha256'] == summary['gameplay_source_sha256'] == source_sha
        for segment in replay['segments']:
            assert segment['avr_host_steps'] == segment['input_frames'] == segment['logic_callbacks']
            assert segment['timing']['jungle_late_draws'] == 0
            assert not segment['late_events']
        movies[name] = summary
    states = sum(v['avr_host_states_compared'] for v in movies.values())
    pictures = sum(v['composition_checks'] for v in movies.values())
    assert states == 24080 and pictures == 122
    first = movies['test']['attempts'][0]['first_nes_differences']
    assert first['inventory']['movie_frame'] == 2836
    assert first['life_state']['movie_frame'] == 3228
    report = dict(passed=True, uze_sha256=sha, gameplay_source_sha256=source_sha,
        changes=['Ten solo spread slots; five per co-op seat',
                 'Exact NES normal and rapid spread velocities and fan order',
                 'Bound valid enemy angles and camera window arithmetic to recover flash'],
        spread=load('spread-core-checks'), build=build,
        avr_host_states_compared=states, sampled_movie_picture_checks=pictures,
        movies=movies, network=net, missed_draw_deadlines=misses,
        same_coop_controller_inputs=True, deadline_accounting_unchanged=True,
        passive_draw_trace=traces, unchanged_modules=unchanged,
        minimum_measured_free_stack=min(v['gap_bytes'] for v in net['stack']),
        package=dict(single_uze=True, dependency_offset=61952,
                     embedded_asset_bytes=build['asset_bytes'], program_crc_verified=True),
        source_reproduction=records['source-reproduction'], checks=names,
        remaining_limitations=['Flame pickup differs at original movie frame 2836; native item follows a different ledge.',
            'Original movie eventually reaches camera 1900 and Game Over at 4079, versus 1991/4191 before this correction.',
            'Second movie still diverges at life-state frames 2883, 15814 and 19846.',
            'Later-level gameplay and full NES parity remain unfinished.'],
        hardware_tested=False, qualification=net['backend'])
    save('spread-fixes-verification', report)
    shutil.copy2(O / 'spread-network-checks.json', O / 'network-game-checks.json')
    save('drawing-optimization-checks', dict(passed=True, uze_sha256=sha,
        zero_deadlines_achieved=True, matched_game_steps=3800, full_jungle_clear=True,
        missed_draw_deadlines_after=misses, same_controller_inputs=True,
        full_report='spread-fixes-verification.json', hardware_tested=False))
    save('assembly-checks', dict(passed=True, uze_sha256=sha, runtime_language='AVR assembly',
        c_translation_units=0, assembly_translation_units=17, full_jungle_clear=True,
        matched_game_steps=3800, new_missed_draw_deadlines=misses,
        minimum_measured_free_stack=report['minimum_measured_free_stack'],
        flash_bytes=build['flash_bytes'], sram_bytes=build['sram_bytes'], hardware_tested=False))
    print(json.dumps({k: report[k] for k in ('passed', 'uze_sha256',
        'avr_host_states_compared', 'sampled_movie_picture_checks', 'missed_draw_deadlines')}, indent=2))


if __name__ == '__main__':
    main()
