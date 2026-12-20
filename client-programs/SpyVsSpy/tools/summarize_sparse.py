#!/usr/bin/env python3
"""Bind native sparse producers, pixel semantics, capacity, archives and partial sizing.

The normal executable is unchanged. These verified native producers are not
an active raster or an incremental renderer and do not establish game cadence.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
from rom import ROOT,Rom,source_rom,write_if_changed
from sparse_format import unpack


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    reports={}
    for name in ('sparse/report.json','sparse/capacity.json','sparse-frame/report.json','sparse-resident-budget/report.json'):
        value=json.loads((ROOT/'data/tests'/name).read_text());assert value['passed']
        assert all(h(ROOT/p)==v for p,v in value['sources'].items()),('Stale sources',name)
        reports[name]=value
    line=reports['sparse/report.json'];field=reports['sparse-frame/report.json'];capacity=reports['sparse/capacity.json'];budget=reports['sparse-resident-budget/report.json']
    for name,r in (('sparse',line),('sparse-frame',field),('sparse-resident-budget',budget)):
        assert h(ROOT/'data/tests'/name/(name+'.elf'))==r.get('fixture_elf_sha256',r.get('elf_sha256'))
    assert line['rom_sha256']==field['rom_sha256']==capacity['rom_sha256']==budget['rom_sha256']==Rom.read(source_rom()).digest
    assert line['frames']==field['frames']==23 and line['lines']==5520 and line['pixels_compared']==1413120
    assert line['encoder_cases']==520 and line['snapshot_replays']==6201 and field['native_calls']==46
    assert line['workspace_bytes']==field['line_workspace_bytes']==278
    assert line['first_cell_alias_cases']==256 and line['pre_encoding_identity_bytes_verified'] and line['in_place_packing_verified']
    assert line['maximum_line_bytes_observed']==capacity['maximum_line_bytes']==100 and capacity['distinct_field_cells']==128
    assert max(len(r['visible_source_color_codes']) for r in line['results'])>16
    assert max(r['composite_cells'] for r in line['results'])>=220
    assert set(line['call_saved_apis'])=={'spy_sparse_line','spy_sparse_encode','spy_sparse_palette'}
    assert field['first_frame_invalidated_before_composition'] and field['first_frame_complete_before_magic_publication']
    assert field['two_buffers_end']==0x1fd60 and field['remaining_spi_bytes_after_buffers']==672
    line_rows={r['name']:r for r in line['results']};archives={}
    for r in field['results']:
        p=ROOT/r['native_field_archive'];raw=p.read_bytes();assert h(p)==r['frame_sha256']
        assert raw[:5]==b'SPRS\1' and struct.unpack_from('<H',raw,8)[0]==240
        assert len(raw)==606+r['payload_bytes'] and sha256(raw[606:]).hexdigest()==r['payload_sha256']==line_rows[r['name']]['encoded_field_sha256']
        offsets=struct.unpack_from('<241H',raw,64);assert offsets[0]==0 and offsets[-1]==len(raw)-606
        for y in range(240):
            encoded=raw[606+offsets[y]:606+offsets[y+1]];assert 68<=len(encoded)<=100 and len(unpack(encoded))==256
        archives[r['native_field_archive']]=h(p)
    current_path=ROOT/'data/tests/stream-runtime/current-binding.json';current=json.loads(current_path.read_text())
    smoke=current_path.with_name('title-report.json');smoke_report=json.loads(smoke.read_text())
    assert current['passed'] and smoke_report['passed'] and h(smoke)==current['smoke_report_sha256']
    assert all(h(ROOT/p)==v for p,v in smoke_report['sources'].items())
    assert h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256'] and h(ROOT/'default/SpyVsSpy.elf')==current['current_elf_sha256']
    manifest_path=ROOT/'data/manifest.json';manifest=json.loads(manifest_path.read_text());assert manifest['source_sha256']==line['rom_sha256']
    sparse_assets={p:v for p,v in manifest['files'].items() if p.startswith('sparse/')};assert len(sparse_assets)==4
    assert all(h(ROOT/'data'/p)==v['sha256'] for p,v in sparse_assets.items())
    report=dict(passed=True,scope=__doc__,rom_sha256=line['rom_sha256'],line_frames=23,line_calls=5520,
        line_pixels=1413120,line_snapshot_replays=6201,native_complete_field_calls=46,
        encoder_cases=520,first_cell_alias_cases=256,maximum_line_bytes=100,capacity_witness_cells=128,
        maximum_composite_cells_observed=max(r['composite_cells'] for r in line['results']),
        maximum_visible_source_palette_codes_observed=max(len(r['visible_source_color_codes']) for r in line['results']),
        line_workspace_bytes=278,lookup_bytes=1025,source_ram_bytes=2048,
        two_spi_frame_bytes=42044,spi_frame_end=0x1fd60,remaining_spi_bytes_after_frames=672,
        partial_program_bytes=budget['fixture_program_bytes'],remaining_program_before_missing_code=budget['remaining_before_missing_code'],
        diagnostic_bss_and_caller_buffers=budget['diagnostic_bss_plus_caller_buffers'],
        remaining_sram_before_production_kernel_uart_stack=budget['remaining_internal_bytes_before_production_kernel_uart_stack'],
        selected_line_cycle_range=line['selected_native_line_cycle_range'],
        selected_full_field_cycle_range=[min(r['native_function_cycles'] for r in field['results']),max(r['native_function_cycles'] for r in field['results'])],
        reports={p:h(ROOT/'data/tests'/p) for p in reports},native_field_archives=archives,
        manifest_sha256=h(manifest_path),current_build_binding_sha256=h(current_path),uze_sha256=current['uze_sha256'],tool_sha256=h(Path(__file__)),
        active_scanout_implemented=False,incremental_renderer_implemented=False,emphasis_calibration_implemented=False,
        full_game_sram_allocation_qualified=False,production_gameplay_integrated=False,production_deadline_qualified=False)
    write_if_changed(ROOT/'data/tests/sparse-summary.json',json.dumps(report,indent=2)+'\n')
    print('PASS: sparse line/field producers, native archives, capacity, partial sizing and current normal build')


if __name__=='__main__':main()
