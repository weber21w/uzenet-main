#!/usr/bin/env python3
"""Bind native BG/refill overlap, original pixels and host cache planning limits.

The planner is host analysis; the native test draws one row at a time. This
does not qualify continuous fields, native plan generation, final cache/flash
fit, gameplay or networking. A valid original-CHR OAM challenge remains rejected.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import zlib
from audit_mux_plan import verify,package
from check_direct_line import vectors
from check_mux_line import transport
from check_sparse_pixel_kernel import expected
from mux_format import plan,receive_count
from rom import ROOT,Rom,source_rom,write_if_changed
from summarize_repeat_video import binary
from summarize_queue_video import raster_instructions


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    native_path = root/'mux-line/report.json'
    native = json.loads(native_path.read_text())
    assert native['passed'] and all(h(ROOT/p) == v for p,v in native['sources'].items())
    assert native['cases'] == len(native['results']) == 3399
    assert native['pixel_checks'] == 831232
    assert sum(r['unsupported_emphasis'] for r in native['results']) == 152
    assert native['spi_bytes_per_row'] == 84 and native['maximum_receive_bytes'] == 35
    total = profiled = 0
    masks = set()
    coverage = []
    specs = [r for r in vectors() if r[-1]]
    assert len(specs) == 3399
    for number,(row,spec) in enumerate(zip(native['results'],specs)):
        name,packet,pal,colors,ppumask,source_path,locations,count,valid = spec
        assert row['name'] == name and row['locations'] == [list(p) for p in locations]
        assert row['unsupported_emphasis'] == bool(ppumask & 224)
        if row['name'].startswith('original-'):
            coverage += [tuple(p) for p in row['locations']]
        if row['unsupported_emphasis']:
            continue
        mask = int(row['mask'],16)
        assert mask == int.from_bytes(packet[:4],'little')
        _,refill = transport(packet,number)
        assert sha256(refill).hexdigest() == row['receive_sha256']
        assert sha256(expected(packet,pal,colors,ppumask)).hexdigest() == row['rgb_sha256']
        assert row['received'] == receive_count(mask)
        assert row['timings']['spy_mux_draw_line'] == 1481
        if row['spi_profiled']:
            assert mask not in masks
            assert row['timings'] == dict(spy_mux_hsync=159,spy_mux_prefix=75,spy_mux_draw_line=1481)
            masks.add(mask);profiled += 1
        else:
            assert mask in masks
        total += row['received']
    assert len(coverage) == len(set(coverage)) == 5520
    assert total == native['received_bytes'] and profiled == native['profiled_cell_masks']
    source = json.loads((root/'sparse-frame/report.json').read_text())
    assert source['passed'] and all(h(ROOT/p) == v for p,v in source['sources'].items())
    archives = {r['native_field_archive']:r['frame_sha256'] for r in source['results']}
    assert len(archives) == 23 and all(h(ROOT/p) == v for p,v in archives.items())
    assert set(coverage) == {(p,y) for p in archives for y in range(240)}
    elf = root/'mux-line/mux-line.elf'
    assert h(elf) == native['fixture_elf_sha256']
    raw,code = elf.with_suffix('.uze').read_bytes(),binary(elf)
    assert len(code) == struct.unpack_from('<I',raw,8)[0] <= 61440
    assert raw[512:512+len(code)] == code and zlib.crc32(code) == struct.unpack_from('<I',raw,334)[0]
    assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
    assert h(elf.with_suffix('.uze')) == h(root/'mux-line/run/fixture.uze') == native['fixture_uze_sha256']
    # Literal reused mixer/sync instructions, with verified relocated SRAM.
    old = root/'direct-line/direct-line.elf'
    old_report = json.loads((root/'direct-line/report.json').read_text())
    assert old_report['passed'] and h(old) == old_report['fixture_elf_sha256']
    assert all(h(ROOT/p) == v for p,v in old_report['sources'].items())
    proof = root/'mux-line/proof'
    proof.mkdir(exist_ok=True)
    alias = proof/'reference-hsync-symbol.elf'
    subprocess.run(['avr-objcopy','--redefine-sym','spy_direct_hsync=spy_mux_hsync',str(old),str(alias)],check=True)
    assert binary(alias,'.text') == binary(old,'.text')
    obj = proof/'mux-fixture.o'
    kernel = next(Path(p).parent for p in native['sources'] if Path(p).name == 'spiram.s')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-I..','-I'+str(kernel),'-DF_CPU=28636360UL',
        '-x','assembler-with-cpp','-c',str(ROOT/'tests/mux_line_fixture.S'),'-o',str(obj)],cwd=ROOT/'default',check=True)
    audio = raster_instructions(alias,elf,obj,('spy_mux_hsync',),False,
        (('spy_packed_audio',24),('sync_pulse',1)))
    audit_path = root/'mux-plan/report.json'
    audit = json.loads(audit_path.read_text())
    assert audit['passed'] and all(h(ROOT/p) == v for p,v in audit['sources'].items())
    assert audit['rom_sha256'] == Rom.read(source_rom()).digest
    assert audit['fields'] == len(audit['results']) == 23 and audit['rows'] == 5520
    assert audit['original_identity_comparisons'] == 1413120 and audit['selected_cache_bytes'] == 1536
    parent_path = root/'direct-frame/report.json'
    parent = json.loads(parent_path.read_text())
    assert audit['native_field_report_sha256'] == h(parent_path)
    assert parent['passed'] and all(h(ROOT/p) == v for p,v in parent['sources'].items())
    for row in audit['results']:
        assert h(ROOT/row['source']) == row['source_sha256']
        field = (ROOT/row['source']).read_bytes()
        chosen = plan(field,1536)
        assert chosen['admitted']
        validated = verify(field,chosen)
        assert all(row[k] == v for k,v in validated.items())
        assert (ROOT/row['plan_file']).read_bytes() == package(field,chosen)
        assert h(ROOT/row['plan_file']) == row['plan_sha256']
        for capacity,result in row['capacities'].items():
            candidate = plan(field,int(capacity))
            assert candidate['admitted'] == result['admitted']
            assert candidate.get('first_missing_row') == result['first_missing_row']
    challenge = audit['original_chr_challenge']
    assert h(ROOT/challenge['source']) == challenge['sha256']
    field = (ROOT/challenge['source']).read_bytes()
    assert not challenge['original_game_reachability_proven'] and challenge['source_rendering_input_valid']
    for capacity,result in challenge['capacities'].items():
        candidate = plan(field,int(capacity))
        assert candidate['admitted'] == result['admitted']
        assert candidate.get('first_missing_row') == result['first_missing_row']
    assert not challenge['capacities']['1536']['admitted']
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),native_report_sha256=h(native_path),
        host_plan_report_sha256=h(audit_path),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        native_cases=3399,native_pixel_checks=831232,native_receive_bytes=total,profiled_cell_masks=profiled,
        original_rows_represented=5520,native_spi_bytes_per_row=84,native_refill_bytes_per_row=[20,35],
        native_row_hsync_clocks=159,native_row_prefix_clocks=75,native_row_draw_clocks=1481,
        original_hsync_instructions=audio,hsync_proof_object_sha256=h(obj),
        host_plan_fields=23,host_plan_rows=5520,host_plan_identity_comparisons=1413120,
        selected_host_plan_cache_bytes=1536,guard_bytes=35,valid_oam_challenge_rejected=True,
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        native_pixel_time_refill_implemented=True,native_field_planner_implemented=False,
        native_cache_credit_publication_implemented=False,continuous_field_timing_qualified=False,
        all_source_inputs_qualified=False,full_game_fit_qualified=False,production_deadline_qualified=False,
        physical_board_qualified=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'mux-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: original native BG/FG pixels with overlapping refill, reused mixer and host plans; valid-OAM capacity failure remains explicit')


if __name__ == '__main__':
    main()
