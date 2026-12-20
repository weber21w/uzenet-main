#!/usr/bin/env python3
"""Bind active prefix arming, packet ownership and one original full-field image.

Six bank/slot combinations deliver one captured scene exactly. The other 21
supported scenes still miss receive deadlines. Palette-band updates, successive
original fields, gameplay, source audio controls and networking remain open.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import zlib
from check_sparse_pixel_kernel import expected
from repeat_format import expand
from repeat_frame_format import rows
from summarize_repeat_video import binary
from summarize_queue_video import raster_instructions
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    reports = {}
    payload = (ROOT/'data/SpyVsSpy.dat').read_bytes()
    for name in ('queue-arm','queue-stream','queue-stream-cadence'):
        report = json.loads((root/name/'report.json').read_text())
        assert report['passed']
        for path,digest in report['sources'].items():
            assert h(ROOT/path) == digest, ('Stale source',name,path)
        for path,digest in report.get('dependencies',{}).items():
            assert h(path) == digest, ('Stale dependency',name,path)
        elf = root/name/(name+'.elf')
        assert h(elf) == report['fixture_elf_sha256']
        uze = elf.with_suffix('.uze')
        assert h(uze) == h(root/name/'run/fixture.uze') == report['fixture_uze_sha256']
        raw,code = uze.read_bytes(),binary(elf)
        size = struct.unpack_from('<I',raw,8)[0]
        assert size == len(code) <= 61440
        assert struct.unpack_from('<I',raw,334)[0] == zlib.crc32(code)
        assert struct.unpack_from('<I',raw,405)[0] == len(payload)
        assert raw[512:512+size] == code
        assert raw[512+size:0xf200] == b'\xff'*(0xf200-512-size)
        assert raw[0xf200:] == payload
        reports[name] = report
    arm,stream,cadence = reports.values()
    assert arm['cases'] == len(arm['results']) == 1445 and arm['cycles'] == 53
    assert arm['prefix_values'] == 256 and arm['slots'] == 3 and arm['row_budgets'] == 241
    assert arm['no_prefix_reads_on_busy_full_eof'] and arm['bad_prefix_latches_fault']
    assert arm['external_memory_unchanged'] and arm['slot_bytes_guarded'] == 384
    assert arm['source_ram_bytes_preserved'] == 2048 and arm['lut_bytes_preserved'] == 1025
    assert arm['porch_body_bytes_received'] == 999 and arm['porch_body_byte_limit'] == 3
    for tail in range(3):
        prefixes = [r for r in arm['results'] if r['tail'] == tail and r['left_before'] == 237
                    and r['ready'] == 1 and r['busy'] == 0]
        assert {r['prefix'] for r in prefixes} == set(range(256))
    assert all(r['cycles'] == 53 for r in arm['results'])
    for tail in range(3):
        assert {r['initial_remaining'] for r in arm['results'] if r['tail'] == tail and r['busy'] == 1} >= set(range(101))
    assert stream['cases'] == len(stream['results']) == 28
    assert stream['original_pixel_checks'] == 368640
    positive = [r for r in stream['results'] if r.get('original_pixels_checked')]
    assert len(positive) == 6 and {(r['bank'],r['rotation']) for r in positive} == {
        (bank,slot) for bank in range(2) for slot in range(3)}
    target = ROOT/'data/tests/sparse-repeat-frame/fields/captured-after-second-start.bin'
    raw = target.read_bytes()
    packets = [p for p,pal in rows(raw,2)]
    original = b''.join(expected(expand(p),raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
                        for y,p in enumerate(packets))
    assert len(original) == 61440
    assert (root/'queue-stream/native-first-field.bin').read_bytes() == original
    for row in positive:
        assert row['source'] == str(target.relative_to(ROOT))
        assert row['checked_rows'] == 240 and row['original_pixel_sha256'] == sha256(original).hexdigest()
        assert row['prefixes'] == 237 and row['received_bytes'] == sum(map(len,packets[2:])) == 3972
        assert row['final_unarmed_rows'] == row['wrong_source_rows'] == 0
        assert row['last_displayed_source_row'] == 239 and row['porch_body_bytes'] == 3
    rejected = [r for r in stream['results'] if r['unsupported_emphasis']]
    limited = [r for r in stream['results'] if not r['unsupported_emphasis'] and not r['original_pixels_checked']]
    assert len(rejected) == 1 and len(limited) == 21
    assert all(r['wrong_source_rows'] > 0 for r in limited)
    assert min(r['porch_body_bytes'] for r in limited) == 129 and max(r['porch_body_bytes'] for r in limited) == 686
    assert not stream['all_scene_streaming_qualified'] and not stream['palette_band_updates_implemented']
    assert cadence['selected_scene_streamed'] and cadence['active_prefix_arming_implemented']
    assert cadence['complete_fields'] == 8 and cadence['samples_checked'] == 2096
    assert [r['received_bytes'] for r in cadence['fields']] == [3972,0,0,0]
    assert [r['received_prefixes'] for r in cadence['fields']] == [237,0,0,0]
    for row in cadence['fields']:
        assert row['fields'] == 2 and row['samples'] == 524
        assert row['sample_interval'] == 1820 and row['field_clocks'] == 476840
        assert row['low_widths'] == [68,142,774]
        assert h(root/'queue-stream-cadence'/f"capture-{row['case']}.json") == row['capture_sha256']
    parent_path = root/'queue-receive-summary.json'
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and parent['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    video_path = root/'queue-video-summary.json'
    video = json.loads(video_path.read_text())
    assert h(video_path) == parent['parent_video_summary_sha256']
    for name in ('queue-video','queue-cadence','queue-receive','queue-receive-cadence'):
        assert json.loads((root/name/'report.json').read_text())['fixture_uze_sha256'] == stream['fixture_uze_sha256']
    assert cadence['fixture_uze_sha256'] == stream['fixture_uze_sha256']
    packed = json.loads((root/'packed-summary.json').read_text())
    for row in stream['results']:
        assert h(ROOT/row['source']) == packed['native_repeat_field_archives'][row['source']]
    obj = root/'queue-video/obj/video.o'
    native = root/'queue-stream/queue-stream.elf'
    unit_proof = raster_instructions(root/'queue-arm/queue-arm.elf',native,obj,('spy_queue_arm',),False)
    raster_proof = raster_instructions(native,root/'queue-video/queue-video.elf',obj)
    cadence_proof = raster_instructions(root/'queue-stream-cadence/queue-stream-cadence.elf',native,obj)
    assert raster_proof == cadence_proof
    for proof in video['tested_resident_instructions'].values():
        assert proof['raster'] == raster_proof
        assert proof['raster']['spy_queue_arm'] == unit_proof['spy_queue_arm']
    current_path = root/'stream-runtime/current-binding.json'
    assert h(current_path) == parent['current_build_binding_sha256']
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,reports={n:h(root/n/'report.json') for n in reports},
        tool_sha256=h(Path(__file__)),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        parent_receive_summary_sha256=h(parent_path),parent_video_summary_sha256=h(video_path),
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        prefix_and_body_guard_cases=1445,isolated_porch_body_bytes=999,prefix_helper_clocks_including_ret=53,
        stream_cases=28,exact_original_scene_cases=6,original_pixel_checks=368640,
        original_field_sha256=h(target),original_pixel_sha256=sha256(original).hexdigest(),
        captured_image_sha256=h(root/'queue-stream/native-first-field.png'),
        scene_prefixes_received=237,scene_body_bytes_received=3972,scene_porch_body_bytes=3,
        other_supported_scenes_with_receive_deadline_failures=21,unsupported_emphasis_cases=1,
        complete_fields=8,continuous_pwm_samples=2096,sample_interval=1820,field_clocks=476840,
        tested_arming_instructions=unit_proof,tested_raster_instructions=raster_proof,
        v2_only_candidate_program_bytes=video['v2_only_candidate_program_bytes'],
        v2_only_candidate_remaining_before_missing_code=video['v2_only_candidate_remaining_before_missing_code'],
        counted_sram_before_final_services_and_stack=video['counted_sram_before_final_services_and_stack'],
        porch_body_byte_limit=3,porch_body_receive_implemented=True,
        active_prefix_receive_publish_display_implemented=True,first_original_scene_field_verified=True,
        palette_band_updates_implemented=False,continuous_original_scene_updates_implemented=False,
        all_scene_streaming_qualified=False,production_deadline_qualified=False,
        physical_board_qualified=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'queue-stream-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: bounded native prefix/body/publication/display and one exact original field; 21 scenes still miss receive deadlines')


if __name__ == '__main__':
    main()
