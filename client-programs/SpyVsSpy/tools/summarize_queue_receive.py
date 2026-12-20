#!/usr/bin/env python3
"""Bind native pixel receive/publication, ownership, display and mixer evidence.

One packet is armed before scanout. Passing verifies bytes and safe handoff,
including late delivery outcomes, not complete or timely field streaming.
"""
from hashlib import sha256
import json
from pathlib import Path
from summarize_repeat_video import binary
from rom import ROOT,write_if_changed
from repeat_frame_format import rows


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    reports = {}
    for name in ('queue-receive','queue-receive-cadence'):
        path = root/name/'report.json'
        report = json.loads(path.read_text())
        assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
        assert all(h(p) == v for p,v in report['dependencies'].items())
        elf = root/name/(name+'.elf')
        assert h(elf) == report['fixture_elf_sha256']
        uze = elf.with_suffix('.uze')
        assert h(uze) == h(root/name/'run/fixture.uze') == report['fixture_uze_sha256']
        raw,code = uze.read_bytes(),binary(elf)
        assert raw[512:512+len(code)] == code
        assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
        reports[name] = report
    receive,cadence = reports.values()
    assert receive['cases'] == len(receive['results']) == 327 and receive['beam_pixels'] == 986112
    assert receive['pixel_receive_publication_implemented'] and receive['received_packet_feeds_raster']
    assert receive['one_armed_packet_only'] and receive['register_receive_state_persisted_at_field_exit']
    valid = [r for r in receive['results'] if not r['unsupported_emphasis']]
    assert len(valid) == 321 and {r['rotation'] for r in valid} == {0,1,2}
    critical = [r for r in valid if r['source'].endswith('maximum-line-capacity.bin') and r['y'] == 6]
    for rotation in range(3):
        assert {r['initial_remaining'] for r in critical if r['rotation'] == rotation} >= set(range(63))
    timed = [r for r in valid if r['timing']]
    assert len(timed) == 3 and {r['rotation'] for r in timed} == {0,1,2}
    for row in timed:
        assert row['received_bytes'] == 62 and row['initial_remaining'] == 62 and row['publication_row'] == 0
        assert row['timing'] == dict(draw_clocks=1479,last_packet_store=1356,first_metadata_store=1445)
    completed = [r for r in valid if r['completed']]
    pending = [r for r in valid if not r['completed']]
    late = [r for r in completed if r['publication_row'] > 1]
    assert len(completed) == 321 and len(pending) == 0 and len(late) == 20
    assert all(r['publication_row'] is None for r in pending)
    assert sum(r['received_bytes'] for r in valid) == 8159
    porch_bytes = 0
    for row in valid:
        packets = [p for p,pal in rows((ROOT/row['source']).read_bytes(),2)][row['y']:row['y']+3]
        remaining = row['initial_remaining']
        for y in range(240):
            count = min(3,remaining)
            porch_bytes += count
            remaining -= count
            displayed = packets[min(y,1)]
            capacity = 2*int.from_bytes(displayed[8:12],'little').bit_count() if displayed[:4] == b'\xff'*4 else 0
            remaining -= min(remaining,capacity)
            if not remaining:
                assert row['publication_row'] == y
                break
        assert remaining == 0 and row['received_bytes'] == row['initial_remaining']
    assert porch_bytes == 1931
    assert cadence['kernel_phase_cases'] == 0 and cadence['one_armed_packet_received']
    assert cadence['complete_fields'] == 8 and cadence['samples_checked'] == 2096
    assert [r['rendering_enabled'] for r in cadence['fields']] == [True,True,False,False]
    assert [r['received_bytes'] for r in cadence['fields']] == [62,0,0,0]
    for row in cadence['fields']:
        assert row['samples'] == 524 and row['sample_interval'] == 1820 and row['field_clocks'] == 476840
        assert row['low_widths'] == [68,142,774]
        assert h(root/'queue-receive-cadence'/f"capture-{row['case']}.json") == row['capture_sha256']
    parent_path = root/'queue-video-summary.json'
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and parent['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    standard = json.loads((root/'queue-cadence/report.json').read_text())
    assert standard['kernel_phase_cases'] == 192 and standard['fixture_uze_sha256'] == cadence['fixture_uze_sha256']
    assert receive['fixture_uze_sha256'] == cadence['fixture_uze_sha256']
    assert h(root/'queue-video/queue-video.uze') == receive['fixture_uze_sha256']
    current_path = root/'stream-runtime/current-binding.json'
    assert h(current_path) == parent['current_build_binding_sha256']
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,reports={name:h(root/name/'report.json') for name in reports},
        cases=327,pixel_checks=986112,received_bytes=8159,porch_body_bytes=1931,pixel_slot_body_bytes=6228,completed_packets=321,pending_packets=0,
        completed_after_third_row_deadline=20,critical_store_before_publish_cases=3,
        remaining_counts_checked=63,physical_slot_rotations_checked=3,complete_fields=8,continuous_pwm_samples=2096,
        parent_video_summary_sha256=h(parent_path),current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),tool_sha256=h(Path(__file__)),
        active_receive_publication_display_implemented=True,porch_body_receive_implemented=True,porch_body_byte_limit=3,one_prearmed_packet_only=True,
        active_prefix_arming_implemented=True,active_prefix_arming_exercised=False,all_scene_streaming_qualified=False,
        production_deadline_qualified=False,physical_board_qualified=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'queue-receive-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: native pixel-time receive -> publish -> display, ownership and continuous mixing; full-field deadlines remain open')


if __name__ == '__main__':
    main()
