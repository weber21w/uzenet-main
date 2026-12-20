#!/usr/bin/env python3
"""Bind native two-pass producers, row encoding and exact shared-row scanout.

Foreground snapshots and background rows are native. Shared-row dictionaries
and streaming cache-credit plans are host inputs; native planning, incremental
production, source timing, gameplay and rollback remain unfinished. The dense
challenge now renders exactly with reuse; this is not a universal admission bound.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import zlib
from audit_mux_plan import package,verify
from direct_frame_format import to_sparse
from mux_foreground_format import BASE,CAPACITY,FG_PIXELS,from_direct,to_sparse_rows
from mux_shared_format import plan
from rom import ROOT,source_rom,write_if_changed
from summarize_repeat_video import binary,symbols


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    reports = {}
    programs = {}
    for name in ('mux-foreground','mux-interleave','mux-shared'):
        report = json.loads((root/name/'report.json').read_text())
        assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
        assert all(h(p) == v for p,v in report.get('dependencies',{}).items())
        elf = root/name/(name+'.elf')
        assert h(elf) == report['fixture_elf_sha256']
        raw,code = elf.with_suffix('.uze').read_bytes(),binary(elf)
        assert len(code) == struct.unpack_from('<I',raw,8)[0] <= 61440
        assert raw[512:512+len(code)] == code and zlib.crc32(code) == struct.unpack_from('<I',raw,334)[0]
        assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
        assert h(elf.with_suffix('.uze')) == h(root/name/'run/fixture.uze') == report['fixture_uze_sha256']
        programs[name] = len(code)
        reports[name] = report
    foreground,interleave,shared = reports.values()
    original_path = root/'direct-frame/report.json'
    original = json.loads(original_path.read_text())
    assert original['passed'] and all(h(ROOT/p) == v for p,v in original['sources'].items())
    audit_path = root/'mux-plan/report.json'
    audit = json.loads(audit_path.read_text())
    assert audit['passed'] and all(h(ROOT/p) == v for p,v in audit['sources'].items())
    assert foreground['native_field_report_sha256'] == h(original_path)
    assert foreground['original_chr_challenge_report_sha256'] == shared['host_plan_report_sha256'] == interleave['host_plan_report_sha256'] == h(audit_path)
    assert h(source_rom()) == foreground['rom_sha256'] == shared['rom_sha256'] == original['rom_sha256']
    assert foreground['fields'] == len(foreground['results']) == 24
    assert foreground['native_fg_calls'] == 48 and foreground['native_bg_rows'] == 5760
    assert foreground['identity_pixel_checks'] == 1474560 and foreground['rejected_background_rows'] == list(range(240,256))
    assert foreground['maximum_snapshot_bytes'] == CAPACITY == 9758
    assert foreground['maximum_snapshot_end'] == BASE+CAPACITY == 0x17f42
    assert foreground['fixture_stack_headroom'] == 256
    fs = symbols(root/'mux-foreground/mux-foreground.elf')
    assert fs['mux_prepare_cache'] == fs['mux_prepare_workspace'] == 0x800400
    assert fs['mux_prepare_lut'] == 0x800b00 and fs['__bss_end'] < 0x800400
    assert fs['_end'] == 0x801000
    fields = {}
    for row in foreground['results']:
        source = ROOT/row['source']
        assert h(source) == row['source_sha256']
        field = source.read_bytes()
        snapshot = ROOT/row['snapshot']
        bg = ROOT/row['second_pass_background']
        assert h(snapshot) == row['snapshot_sha256'] and h(bg) == row['second_pass_background_sha256']
        assert snapshot.read_bytes() == from_direct(field) and snapshot.stat().st_size == row['snapshot_bytes']
        assert row['foreground_bytes'] == row['snapshot_bytes']-FG_PIXELS
        packets = to_sparse_rows(snapshot.read_bytes(),bg.read_bytes())
        raw = to_sparse(field)
        offsets = struct.unpack_from('<241H',raw,64)
        assert all(p == raw[606+offsets[y]:606+offsets[y+1]] for y,p in enumerate(packets))
        assert sha256(b''.join(packets)).hexdigest() == row['reconstructed_sparse_sha256']
        fields[row['name']] = (row,field)
    assert interleave['cases'] == interleave['accepted']+interleave['rejected'] and interleave['rejected'] >= 16
    assert interleave['covered_source_rows'] == 5520 and len(interleave['coverage']) == 23
    for row in interleave['coverage']:
        assert row['rows'] == 240 and h(ROOT/row['source']) == row['sha256']
    assert shared['cases'] == len(shared['results']) == 24
    assert shared['host_identity_checks'] == 1474560
    native_fields = 0
    for row in shared['results']:
        fg,field = fields[row['name']]
        assert row['source_sha256'] == fg['source_sha256']
        chosen = plan(field)
        proof = verify(field,chosen)
        assert all(row[k] == v for k,v in proof.items())
        data = bytearray(package(field,chosen))
        data[4] = 2
        data[54] = int(chosen['refill_bytes'] != 0)
        path = ROOT/row['plan_file']
        assert path.read_bytes() == data and h(path) == row['plan_sha256']
        changed = chosen['immutable_foreground_cache'] and chosen['shared_foreground_bytes'] > 0
        assert row['native_fields'] == (2 if changed else 0)
        if changed:
            assert row['cache_resets_after_startup'] == 0 and data[54] == 0
            assert row['distinct_foreground_bytes'] == chosen['distinct_foreground_bytes']
        native_fields += row['native_fields']
    assert shared['native_fields'] == native_fields and shared['native_pixel_checks'] == native_fields*61440
    dense, = [r for r in shared['results'] if r['name'] == 'original-chr-oam-challenge']
    assert dense['foreground_bytes'] == 8192 and dense['distinct_foreground_bytes'] == 960
    assert dense['distinct_foreground_rows'] == 15 and dense['native_fields'] == 2
    assert not audit['original_chr_challenge']['capacities']['1536']['admitted'], 'Legacy failure retained'
    preceding_path = root/'mux-field-summary.json'
    preceding = json.loads(preceding_path.read_text())
    assert preceding['passed'] and preceding['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    assert shared['fixture_uze_sha256'] == json.loads(
        (root/'mux-field/report.json').read_text())['fixture_uze_sha256']
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),
        reports={name:h(root/name/'report.json') for name in reports},program_bytes=programs,
        preceding_summary_sha256=h(preceding_path),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        native_foreground_fields=24,native_foreground_calls=48,native_background_rows=5760,
        identity_pixel_checks=1474560,snapshot_base=BASE,maximum_snapshot_bytes=CAPACITY,
        native_interleave_cases=interleave['cases'],native_interleave_rejections=interleave['rejected'],
        interleave_cycles=[interleave['native_cycles_min'],interleave['native_cycles_max']],
        shared_plan_fields=24,native_shared_fields=native_fields,native_shared_pixel_checks=shared['native_pixel_checks'],
        dense_challenge_original_fg_bytes=8192,dense_challenge_distinct_fg_bytes=960,
        native_two_pass_composition_implemented=True,native_row_interleaving_implemented=True,
        exact_row_sharing_host_implemented=True,dense_challenge_native_scanout_passed=True,
        native_field_planner_implemented=False,all_source_inputs_qualified=False,
        incremental_preparation_implemented=False,production_deadline_qualified=False,full_game_fit_qualified=False,
        physical_board_qualified=False,source_audio_controls_qualified=False,gameplay_integrated=False,uzenet_implemented=False,
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'mux-producer-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: native two-pass composition/row encoder and exact shared-FG fields; native cache planning/gameplay remain open')


if __name__ == '__main__':
    main()
