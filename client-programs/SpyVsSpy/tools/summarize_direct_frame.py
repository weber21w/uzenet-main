#!/usr/bin/env python3
"""Bind lossless native field construction, live BG scanout and resident glue.

Foreground data survives in SPI, but a resident FG cache and continuous scene
publication are missing. CLI composition takes multiple video fields; this
does not establish production gameplay, waveform fidelity or network replay.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import zlib
from direct_frame_format import BASE,CAPACITY,HEADER,FOREGROUND,MAX_FOREGROUND,from_sparse,to_sparse,tile_inventory
from rom import ROOT,Rom,source_rom,write_if_changed
from summarize_repeat_video import binary,symbols
from summarize_queue_video import raster_instructions


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def package(elf,report,run):
    assert h(elf) == report['fixture_elf_sha256']
    raw,code = elf.with_suffix('.uze').read_bytes(),binary(elf)
    assert len(raw) == 125392 and len(code) == struct.unpack_from('<I',raw,8)[0] <= 61440
    assert raw[512:512+len(code)] == code
    assert struct.unpack_from('<I',raw,334)[0] == zlib.crc32(code)
    assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
    assert h(elf.with_suffix('.uze')) == h(run/'fixture.uze') == report['fixture_uze_sha256']


def main():
    root = ROOT/'data/tests'
    reports = {}
    for name in ('direct-frame','direct-live-video','direct-frame-resident-budget'):
        path = root/name/'report.json'
        r = json.loads(path.read_text())
        assert r['passed'] and all(h(ROOT/p) == v for p,v in r['sources'].items())
        assert all(h(p) == v for p,v in r.get('dependencies',{}).items())
        reports[name] = r
    frame,live,budget = reports.values()
    assert frame['rom_sha256'] == Rom.read(source_rom()).digest
    assert frame['frames'] == len(frame['results']) == 23 and frame['native_calls'] == 46 and frame['rows'] == 5520
    assert h(root/'sparse-frame/report.json') == frame['original_native_report_sha256']
    assert live['native_frame_report_sha256'] == h(root/'direct-frame/report.json')
    assert live['full_original_background_images'] == len(live['results']) == 5
    assert live['pixel_checks'] == 312320 and not live['host_supplies_generated_planes']
    assert frame['frame_base'] == BASE and frame['frame_capacity'] == CAPACITY == 25118
    assert BASE+CAPACITY == 123422 <= 131072
    fields = {}
    inventories = []
    for row in frame['results']:
        path = ROOT/row['source']
        assert h(path) == row['source_sha256']
        raw = path.read_bytes()
        data = (ROOT/row['native_field']).read_bytes()
        assert h(ROOT/row['native_field']) == row['native_field_sha256']
        assert data == from_sparse(raw) and to_sparse(data) == raw
        assert len(data) == row['field_bytes'] <= CAPACITY
        inventory = tile_inventory(raw)
        assert all(row[k] == v for k,v in inventory.items())
        inventories.append(inventory)
        fields[row['name']] = row
    for row in live['results']:
        native = fields[row['name']]
        assert row['source_sha256'] == native['source_sha256']
        assert row['native_field_sha256'] == native['native_field_sha256']
        assert row['native_function_cycles'] == native['native_function_cycles']
        assert row['rows_checked'] == 240 and row['second_field_probes'] == [0,15,16,239]
    package(root/'direct-frame/direct-frame.elf',frame,root/'direct-frame/run')
    package(root/'direct-live-video/direct-live-video.elf',live,root/'direct-live-video/run')
    baseline_path = root/'direct-video-resident-budget/report.json'
    baseline = json.loads(baseline_path.read_text())
    assert baseline['passed'] and h(baseline_path) == budget['baseline_report_sha256']
    assert all(h(ROOT/p) == v for p,v in baseline['sources'].items())
    assert budget['program_bytes'] == 57851 and budget['remaining_before_missing_code'] == 3589
    assert budget['counted_sram_before_services_and_stack'] == 3923
    assert budget['remaining_before_services_and_stack'] == 173
    assert budget['producer_link_relaxation_disabled'] and not budget['packaged']
    obj = Path(budget['producer_object'])
    assert h(obj) == budget['producer_object_sha256'] and not int.from_bytes(obj.read_bytes()[36:40],'little') & 0x80
    resident = root/'direct-frame-resident-budget/direct-frame-resident-budget.elf'
    assert h(resident) == budget['fixture_elf_sha256']
    assert set(baseline['roots']) | {'spy_direct_frame'} == set(budget['roots'])
    assert set(budget['roots']) <= set(symbols(resident))
    sections = {p[0]:(int(p[1]),int(p[2])) for line in subprocess.check_output(
        ['avr-size','-A',str(resident)],text=True).splitlines() if len(p:=line.split()) == 3 and p[0].startswith('.')}
    assert sum(sections.get(n,(0,0))[0] for n in ('.text','.data')) == budget['program_bytes']
    memory = {n:[at-0x800000,at-0x800000+count] for n,(count,at) in sections.items()
        if n in ('.bss','.data','.noinit') and count}
    assert memory == baseline['sram_sections'] == budget['sram_sections']
    assert sum(b-a for a,b in memory.values())+sum(baseline['excluded_caller_buffers'].values()) == 3923
    for record in baseline['relaxation']['objects']:
        assert h(record['source']) == record['source_sha256'] and h(record['object']) == record['object_sha256']
    frame_proof = raster_instructions(root/'direct-frame/direct-frame.elf',resident,obj,('spy_direct_frame',),False)
    live_proof = raster_instructions(root/'direct-live-video/direct-live-video.elf',resident,obj,('spy_direct_frame',),False)
    assert frame_proof == live_proof
    regions = (('direct_workspace',278),('spy_packed_palrow',256),('spy_packed_audio',24),
        ('sync_pulse',1),('sync_flags',1),('render_lines_count',1))
    names = ('spy_direct_hsync','spy_direct_prefix','spy_direct_draw_line','spy_direct_palette_finish')
    raster_proof = raster_instructions(root/'direct-live-video/direct-live-video.elf',resident,
        root/'direct-live-video/obj/video.o',names,True,regions,'spy_video_direct')
    old = json.loads((root/'direct-video-summary.json').read_text())
    assert old['passed'] and old['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    assert raster_proof == old['tested_resident_field_instructions']
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    cycles = [r['native_function_cycles'] for r in frame['results']]
    result = dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),
        reports={n:h(root/n/'report.json') for n in reports},qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        preceding_raster_summary_sha256=h(root/'direct-video-summary.json'),original_fields=23,native_calls=46,
        original_rows=5520,full_original_background_images=5,live_scanout_pixel_checks=312320,
        field_layout=dict(base=BASE,background_bytes=HEADER,foreground_offset=FOREGROUND,
            maximum_foreground_bytes=MAX_FOREGROUND,total_reserved=CAPACITY,end=BASE+CAPACITY),
        native_preparation_cycles=[min(cycles),max(cycles)],
        maximum_distinct_composed_tiles=max(r['distinct_composed_tiles'] for r in inventories),
        maximum_full_field_tile_bytes=max(r['full_field_tile_bytes'] for r in inventories),
        maximum_distinct_tiles_in_eight_rows=max(r['maximum_distinct_tiles_in_eight_rows'] for r in inventories),
        tested_resident_producer_instructions=frame_proof,tested_resident_raster_instructions=raster_proof,
        partial_program_bytes=57851,remaining_program_before_missing_code=3589,
        counted_sram_before_final_services_and_stack=3923,remaining_sram_before_final_services_and_stack=173,
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        native_lossless_field_preparation_implemented=True,native_background_preparation_feeds_scanout=True,
        host_supplies_generated_planes=False,full_field_foreground_cache_implemented=False,
        continuous_publication_implemented=False,production_deadline_qualified=False,
        relaxed_gameplay_callee_execution_qualified=False,physical_board_qualified=False,
        gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'direct-frame-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: 23 lossless native direct fields, five live-input original BG images and resident producer/raster glue; FG cache/deadlines remain open')


if __name__ == '__main__':
    main()
