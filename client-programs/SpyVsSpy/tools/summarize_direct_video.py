#!/usr/bin/env python3
"""Bind direct SPI BG pixels, composed SRAM FG, palette handoff and resident code.

Five background-only original images stream completely, with host-installed
planes from native archives. Mixed fields repeat one native-prepared FG row.
Production background generation, a full-field FG cache, source scheduling,
gameplay, board geometry and networking remain unfinished.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import zlib
from check_sparse_pixel_kernel import expected
from rom import ROOT,Rom,source_rom,write_if_changed
from summarize_repeat_video import binary
from summarize_queue_video import raster_instructions


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    reports = {}
    for name in ('direct-line','direct-field','direct-cadence','direct-video-resident-budget'):
        path = root/name/'report.json'
        report = json.loads(path.read_text())
        assert report['passed']
        for p,v in report['sources'].items():
            assert h(ROOT/p) == v, ('Stale source',name,p)
        assert all(h(p) == v for p,v in report.get('dependencies',{}).items())
        elf = root/name/(name+'.elf')
        assert h(elf) == report['fixture_elf_sha256']
        if name != 'direct-video-resident-budget':
            raw,code = elf.with_suffix('.uze').read_bytes(),binary(elf)
            size = struct.unpack_from('<I',raw,8)[0]
            assert size == len(code) <= 61440 and raw[512:512+size] == code
            assert struct.unpack_from('<I',raw,334)[0] == zlib.crc32(code)
            assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
            assert raw[512+size:0xf200] == b'\xff'*(0xf200-512-size)
            assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
            assert h(elf.with_suffix('.uze')) == h(root/name/'run/fixture.uze') == report['fixture_uze_sha256']
        reports[name] = report
    line,field,cadence,budget = reports.values()
    assert line['cases'] == len(line['results']) == 3656 and line['pixel_checks'] == 831232
    assert sum(not r['valid_split'] for r in line['results']) == 257
    assert sum(r['unsupported_emphasis'] for r in line['results']) == 152
    assert all(r['spi_byte_starts'] == 64 and r['minimum_spi_start_spacing'] >= 16 for r in line['results'] if r.get('pixels'))
    assert {r['foreground_cells'] for r in line['results'] if r.get('pixels')} >= {0,16}
    native_path = root/'sparse-frame/report.json'
    native = json.loads(native_path.read_text())
    assert native['passed'] and native['rom_sha256'] == Rom.read(source_rom()).digest
    assert all(h(ROOT/p) == v for p,v in native['sources'].items())
    archives = {r['native_field_archive']:r['frame_sha256'] for r in native['results']}
    assert len(archives) == 23 and all(h(ROOT/p) == v for p,v in archives.items())
    covered = [tuple(p) for r in line['results'] if r['name'].startswith('original-') for p in r['locations']]
    assert len(covered) == len(set(covered)) == 5520
    assert set(covered) == {(p,y) for p in archives for y in range(240)}
    assert field['cases'] == len(field['results']) == 46 and field['pixel_checks'] == 442112
    whole = [r for r in field['results'] if r['whole_original_bg']]
    assert len(whole) == 5 and sum(r['unsupported_emphasis'] for r in field['results']) == 2
    for row in whole:
        raw = (ROOT/row['source']).read_bytes()
        offsets = struct.unpack_from('<241H',raw,64)
        image = bytearray()
        for y in range(240):
            packet = raw[606+offsets[y]:606+offsets[y+1]]
            assert packet[:4] == bytes(4)
            image += expected(packet,raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
        assert row['rows_checked'] == 240 and row['pixel_sha256'] == sha256(image).hexdigest()
    assert cadence['kernel_phase_cases'] == len(cadence['phases']) == 192
    assert cadence['complete_fields'] == 8 and cadence['samples_checked'] == 2096
    assert cadence['fixture_uze_sha256'] == field['fixture_uze_sha256']
    for row in cadence['fields']:
        assert row['samples'] == 524 and row['sample_interval'] == 1820 and row['field_clocks'] == 476840
        assert row['low_widths'] == [68,142,774]
        assert h(root/'direct-cadence'/f"capture-{row['case']}.json") == row['capture_sha256']
    assert not budget['packaged'] and budget['program_bytes'] == 57245 and budget['remaining_before_missing_code'] == 4195
    assert budget['counted_sram_before_services_and_stack'] == 3923 and budget['remaining_before_services_and_stack'] == 173
    assert {'spy_gameplay_loop_9a43','spy_nmi_interrupt_8066','spy_sparse_line','spy_sparse_encode',
            'spy_inventory_discard_both_856f'} <= set(budget['roots'])
    for record in budget['relaxation']['objects']:
        assert h(record['source']) == record['source_sha256'] and h(record['object']) == record['object_sha256']
    regions = (('direct_workspace',278),('spy_packed_palrow',256),('spy_packed_audio',24),
               ('sync_pulse',1),('sync_flags',1),('render_lines_count',1))
    field_elf = root/'direct-field/direct-field.elf'
    obj = root/'direct-field/obj/video.o'
    resident = root/'direct-video-resident-budget/direct-video-resident-budget.elf'
    names = ('spy_direct_hsync','spy_direct_prefix','spy_direct_draw_line','spy_direct_palette_finish')
    resident_proof = raster_instructions(field_elf,resident,obj,names,True,regions,'spy_video_direct')
    cadence_proof = raster_instructions(field_elf,root/'direct-cadence/direct-cadence.elf',obj,names,True,regions,'spy_video_direct')
    assert resident_proof == cadence_proof
    prefix_proof = raster_instructions(root/'direct-line/direct-line.elf',field_elf,obj,
        ('spy_direct_hsync','spy_direct_prefix'),False,regions)
    split_obj, = [r['object'] for r in budget['relaxation']['objects'] if Path(r['source']).name == 'direct_split.S']
    split_proof = raster_instructions(root/'direct-line/direct-line.elf',resident,split_obj,('spy_direct_split',),False)
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,reports={n:h(root/n/'report.json') for n in reports},
        tool_sha256=h(Path(__file__)),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        native_frame_report_sha256=h(native_path),original_native_field_archives=archives,
        line_cases=3656,line_pixel_checks=831232,original_rows_represented=5520,invalid_split_cases=257,
        full_original_background_images=5,field_pixel_checks=442112,background_bytes_per_row=64,
        background_bytes_per_field=15360,background_source_from_host_native_archives=True,
        kernel_phase_cases=192,complete_fields=8,continuous_pwm_samples=2096,
        tested_resident_field_instructions=resident_proof,tested_shared_prefix_instructions=prefix_proof,
        tested_resident_split_instructions=split_proof,partial_program_bytes=57245,
        remaining_program_before_missing_code=4195,counted_sram_before_final_services_and_stack=3923,
        remaining_sram_before_final_services_and_stack=173,current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        direct_background_streaming_implemented=True,palette_band_updates_implemented=True,
        production_background_field_producer_implemented=False,full_field_foreground_cache_implemented=False,
        all_scene_streaming_qualified=False,production_deadline_qualified=False,physical_board_qualified=False,
        source_audio_controls_qualified=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'direct-video-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: direct SPI backgrounds, 4bpp FG rows, palette bands, continuous mixing and resident instructions; full FG cache/gameplay remain open')


if __name__ == '__main__':
    main()
