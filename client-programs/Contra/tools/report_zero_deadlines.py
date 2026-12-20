"""Assemble the same-route zero-deadline qualification from measured reports."""
import collections, hashlib, json, shutil, struct, zlib
from pathlib import Path

R=Path(__file__).resolve().parents[1];O=R/'build/jungle'


def main():
    def load(name):return json.loads((O/(name+'.json')).read_text())
    def save(name,value):(O/(name+'.json')).write_text(json.dumps(value,indent=2)+'\n')
    def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
    build=load('build');sha=build['uze_sha256'];uze=(R/'default/CONTRA.UZE').read_bytes()
    assert hashlib.sha256(uze).hexdigest()==sha
    assert uze==(O/'CONTRA.UZE').read_bytes()
    assert uze[61952:]==(O/'CONTRA.DAT').read_bytes()
    assert len(uze)==build['uze_bytes']==61952+build['asset_bytes']
    program=(O/'CONTRA.bin').read_bytes()
    assert len(program)<=61440 and uze[512:512+len(program)]==program
    assert uze[512+len(program):61952]==b'\xff'*(61440-len(program))
    assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)&0xffffffff
    assert struct.unpack_from('<I',uze,405)[0]==build['asset_bytes']
    names=['zero-tile-cache-network','checks','baked-tile-checks','projectile-checks',
           'network-raster-checks','network-desync-checks','source-reproduction']
    records={name:load(name) for name in names}
    for name,record in records.items():
        assert record['passed'] and record['uze_sha256']==sha,name
    net=records['zero-tile-cache-network'];baseline=load('pre-zero-test2/network-game-checks')
    assert net['matched_game_steps']==baseline['matched_game_steps']==3800
    assert net['full_jungle_clear'] and not net['stream_underflows']
    misses=[v['jungle_late_draws'] for v in net['timing']]
    assert misses==[0,0]
    for v in net['timing']:
        assert v['audio_underruns']==v['pcm_underruns']==v['video_misses']==0
    assert net['final_game']==baseline['final_game']
    old_inputs=load('test2-fixes-network/inputs');new_inputs=load('zero-tile-cache/inputs')
    assert all(a[:3800]==b[:3800] for a,b in zip(old_inputs,new_inputs))
    assert (O/'jungle-coop-route.json').read_bytes()==(O/'pre-zero-test2/jungle-coop-route.json').read_bytes()
    unchanged=['src/gameplay.c','src/gameplay.h','src/avr/gameplay.s','src/avr/gameplay_data.inc',
               'src/avr/audio.s','src/audio/2a03_inline.s','src/avr/projectiles.s']
    for name in unchanged:
        assert (R/name).read_bytes()==(O/'pre-zero-test2'/name).read_bytes(),name
    current=(R/'src/avr/runtime.s').read_text()
    previous=(O/'pre-zero-test2/src/avr/runtime.s').read_text()
    def deadline_block(source):
        start=source.index('\tlds r24,jungle_transition\t')
        return source[start:source.index('JunglePresented:',start)]
    assert deadline_block(current)==deadline_block(previous)
    bench=load('dirty-scenes-benchmark')
    assert bench['current']['uze_sha256']==sha
    assert bench['baseline']['placements']==bench['current']['placements']
    negative=records['network-desync-checks']
    assert all(negative['desync_detected']) and all(negative['returned_to_menu'])
    assembly=load('assembly-inputs')
    assert assembly['uze_sha256']==sha and assembly['c_translation_units']==0
    assert len(assembly['translation_units'])==17
    for item in assembly['translation_units']:
        assert digest(R/item['source'])==item['source_sha256']
    trace=[]
    for peer in range(2):
        rows=[json.loads(line) for line in (O/f'zero-tile-cache/draw-trace-{peer}.jsonl').read_text().splitlines()]
        observations=[]
        for row in rows[1:]:
            raw=bytes.fromhex(row['hex'])
            observations.append(tuple(int.from_bytes(raw[i:i+2],'little') for i in range(0,6,2)))
        assert all(late==0 for field,last,late in observations)
        elapsed=[b[1]-a[1] for a,b in zip(observations,observations[1:]) if a[1]]
        assert max(elapsed)<=2
        trace.append(dict(peer=peer,completed_compositions=len(observations),
                          subsequent_presentation_field_intervals=dict(collections.Counter(elapsed))))
    report=dict(passed=True,status='full_two_player_jungle_zero_draw_deadlines',uze_sha256=sha,
        matched_game_steps=3800,full_jungle_clear=True,missed_draw_deadlines=misses,
        baseline_missed_draw_deadlines=[v['jungle_late_draws'] for v in baseline['timing']],
        same_controller_inputs=True,controller_route_frames=len(load('jungle-coop-route')),
        target_draw_period_fields=2,deadline_accounting_unchanged=True,
        gameplay_and_mixer_modules_unchanged=unchanged,
        changes=['fold aligned opaque patches into temporary background-cache tiles',
                 'match opaque tile image and coverage across object-list shifts',
                 'restore cache IDs before streaming resumes',
                 'clip mobile actors before computing source rows; join nearby dirty spans',
                 'bound camera arithmetic and background restoration; reuse leaf-helper scratch registers',
                 'unroll the unchanged wrapping state checksum'],
        build=build,network=net,passive_draw_trace=trace,
        local_composition_checks=len(records['checks']['gameplay_composition_scenes']),
        additional_composition_checks=records['baked-tile-checks']['composition_checks'],
        actor_placement_checks=bench['actor_placement_checks'],
        sampled_renderer_cycle_reduction_percent=bench['renderer_cycle_reduction_percent'],
        minimum_measured_free_stack=min(v['gap_bytes'] for v in net['stack']),
        package=dict(single_uze=True,dependency_offset=61952,embedded_asset_bytes=build['asset_bytes'],
                     program_crc_verified=True),
        source_reproduction=records['source-reproduction'],checks=list(records),
        historical_movie_qualification='pre-zero-test2/test2-fixes-verification.json; original hashes retained',
        hardware_tested=False,qualification=net['backend'])
    save('zero-deadline-verification',report)
    shutil.copy2(O/'zero-tile-cache-network.json',O/'network-game-checks.json')
    draw=dict(passed=True,uze_sha256=sha,zero_deadlines_achieved=True,
        current_checkpoint='Stable opaque tile cache and bounded AVR renderer',
        matched_game_steps=3800,full_jungle_clear=True,
        missed_draw_deadlines_after=misses,controller_route_frames=report['controller_route_frames'],
        previous_checkpoint=dict(report='pre-zero-test2/network-game-checks.json',
            matched_game_steps=3800,missed_draw_deadlines=report['baseline_missed_draw_deadlines']),
        same_controller_inputs=True,full_report='zero-deadline-verification.json',hardware_tested=False)
    save('drawing-optimization-checks',draw)
    save('assembly-checks',dict(passed=True,uze_sha256=sha,runtime_language='AVR assembly',
        c_translation_units=0,assembly_translation_units=17,full_jungle_clear=True,
        matched_game_steps=3800,new_missed_draw_deadlines=misses,
        minimum_measured_free_stack=report['minimum_measured_free_stack'],
        flash_bytes=build['flash_bytes'],sram_bytes=build['sram_bytes'],hardware_tested=False))
    save('zero-optimization-status',dict(status='complete',uze_sha256=sha,
        report='zero-deadline-verification.json',missed_draw_deadlines=misses))
    print(json.dumps({k:report[k] for k in ['passed','uze_sha256','matched_game_steps',
        'full_jungle_clear','missed_draw_deadlines','baseline_missed_draw_deadlines',
        'additional_composition_checks','actor_placement_checks','minimum_measured_free_stack']},indent=2))


if __name__=='__main__':main()
