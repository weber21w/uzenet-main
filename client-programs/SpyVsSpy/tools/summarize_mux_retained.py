#!/usr/bin/env python3
"""Bind native retained updates through complete MUXR plans to raster pixels.

Preparation occurs before scanout is armed. Complete cache plans are rebuilt;
this does not establish live incremental allocation, source gameplay timing,
audio controls, hardware fidelity or a full-game/rollback memory bound.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import subprocess
from unittest.mock import patch
import zlib
from audit_mux_plan import package
from mux_shared_format import plan
from rom import ROOT, source_rom, write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary, symbols
from summarize_sparse_cell import compiled_section


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def relay_instructions(cold, video, obj):
    """Bind the small packet-to-split relay, retaining CALL versus JMP bits."""
    name = 'spy_mux_retained_background_row'
    section = '.text.'+name
    original = bytearray(binary(obj, section))
    rels = [line.split() for line in subprocess.check_output(['avr-objdump', '-r', '-j', section, str(obj)], text=True).splitlines()
            if re.match(r'^[0-9a-f]{8}\s+R_AVR_', line)]
    normalized = []
    for elf in (cold, video):
        syms, data = symbols(elf), binary(elf, '.text')
        code, source = bytearray(data[syms[name]:syms[name]+len(original)]), original.copy()
        for at, kind, value in rels:
            offset = int(at, 16)
            target, _, addend = value.partition('+')
            expected = syms[target.removeprefix('.text.')]+(int(addend, 16) if addend else 0)
            actual_op = int.from_bytes(code[offset:offset+2], 'little')
            source_op = int.from_bytes(source[offset:offset+2], 'little')
            if kind == 'R_AVR_CALL':
                assert actual_op & 0xfe0e == source_op & 0xfe0e in (0x940c, 0x940e)
                target = int.from_bytes(code[offset+2:offset+4], 'little') | ((actual_op & 1) << 16) | ((actual_op & 0x1f0) << 13)
                assert target*2 == expected
                value = (source_op & 0xfe0e).to_bytes(2, 'little')+bytes(2)
                code[offset:offset+4] = source[offset:offset+4] = value
            else:
                assert kind == 'R_AVR_7_PCREL' and actual_op & 0xfc07 == source_op & 0xfc07
                relative = (actual_op >> 3) & 127
                if relative & 64:
                    relative -= 128
                assert syms[name]+offset+2+relative*2 == expected
                value = (source_op & 0xfc07).to_bytes(2, 'little')
                code[offset:offset+2] = source[offset:offset+2] = value
        assert code == source
        normalized.append(code)
    assert normalized[0] == normalized[1]
    return dict(bytes=len(original), relocations=len(rels), fixed_instruction_bits_match_source=True,
                normalized_instruction_sha256=sha256(normalized[0]).hexdigest())


def instruction_bindings(root):
    cold = root/'mux-retained-plan/mux-retained-plan.elf'
    video = root/'mux-retained-video/mux-retained-video.elf'
    old = root/'mux-complete-plan/mux-complete-plan.elf'
    proof_dir = root/'mux-retained-video/proof'
    proof_dir.mkdir(exist_ok=True)
    renamed = {'spy_mux_retained_foreground': 'spy_mux_foreground',
               'spy_mux_retained_foreground_publish': 'spy_mux_foreground_publish',
               'spy_sparse_retained_packet': 'spy_sparse_oam_line',
               'spy_mux_retained_background_row': 'spy_mux_background_row',
               'spy_mux_retained_shared': 'spy_mux_native_field',
               'spy_mux_retained_shared_publish': 'spy_mux_native_field_publish',
               'spy_mux_retained_field': 'spy_mux_complete_field',
               'spy_mux_retained_field_publish': 'spy_mux_complete_field_publish'}
    def mapped_symbols(path):
        result = symbols(path)
        for new, previous in renamed.items():
            if new not in result and previous in result:
                result[new] = result[previous]
        if 'mux_palette_bands' not in result and 'spy_sparse_oam' in result:
            result['mux_palette_bands'] = result['spy_sparse_oam']
        return result
    proofs, inherited = {}, {}
    for stem, names in (
        ('mux_retained_field', ('spy_mux_retained_foreground', 'spy_mux_retained_shared', 'spy_mux_retained_field')),
        ('sparse_retained_packet', ('spy_sparse_retained_packet',)),
        ('sparse_retained', ('spy_sparse_retained_init', 'spy_sparse_retained_update')),
    ):
        obj = proof_dir/(stem+'.o')
        subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-g', '-Dspy_sparse_oam=mux_palette_bands',
                        '-x', 'assembler-with-cpp', '-c', str(ROOT/'src'/(stem+'.S')), '-o', str(obj)], cwd=ROOT/'default', check=True)
        with patch('summarize_queue_video.symbols', mapped_symbols):
            result = raster_instructions(cold, video, obj, names, False)
            if stem == 'mux_retained_field':
                inherited.update(raster_instructions(old, cold, obj, names, False))
        for name in names:
            compiled_section(obj, name, result[name])
        proofs.update(result)
        if stem == 'sparse_retained_packet':
            proofs['spy_mux_retained_background_row'] = relay_instructions(cold, video, obj)
    # Decoder LUT bytes also exist in the palette producer. Decode the actual
    # LDI address and require the complete source table there, allowing either
    # identical copy while still binding every fixed instruction/relocation.
    obj = proof_dir/'sparse_decode.o'
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-g', '-x', 'assembler-with-cpp',
                    '-c', str(ROOT/'src/sparse_decode.S'), '-o', str(obj)], cwd=ROOT/'default', check=True)
    vertices = binary(obj, '.progmem.spy_sparse_decoding')
    assert vertices == (ROOT/'data/sparse/pair-vertices.bin').read_bytes()
    offsets = {}
    for line in subprocess.check_output(['avr-objdump', '-r', '-j', '.text.spy_sparse_decode', str(obj)], text=True).splitlines():
        if re.match(r'^[0-9a-f]{8}\s+R_AVR_', line):
            at, kind, value = line.split()
            if value == '.progmem.spy_sparse_decoding':
                offsets[kind] = int(at, 16)
    def decoder_symbols(path):
        result = mapped_symbols(path)
        if Path(path) in (cold, video):
            data = binary(path, '.text')
            def immediate(kind):
                at = result['spy_sparse_decode']+offsets[kind]
                op = int.from_bytes(data[at:at+2], 'little')
                return ((op >> 4) & 0xf0) | (op & 15)
            address = immediate('R_AVR_LO8_LDI') | immediate('R_AVR_HI8_LDI') << 8
            assert data[address:address+257] == vertices
            result['.progmem.spy_sparse_decoding'] = address
        return result
    with patch('summarize_queue_video.symbols', decoder_symbols):
        decoded = raster_instructions(cold, video, obj, ('spy_sparse_decode',), False)
    compiled_section(obj, 'spy_sparse_decode', decoded['spy_sparse_decode'])
    proofs.update(decoded)
    regions = (('mux_palette_bands', 240), ('spy_packed_palrow', 16), ('spy_packed_audio', 24),
               ('mux_stream_pointer', 2), ('mux_reload_required', 1), ('mux_reload_due', 1),
               ('sync_pulse', 1), ('sync_flags', 1), ('render_lines_count', 1))
    raster = raster_instructions(root/'mux-complete-video/mux-complete-video.elf', video,
        root/'mux-retained-video/obj/video.o', ('spy_mux_hsync', 'spy_mux_prefix', 'spy_mux_draw_line'), True, regions, 'spy_video_mux')
    return dict(cold_and_raster_source_instructions=proofs, reused_compactor_and_planner_instructions=inherited,
                inherited_raster_and_inline_audio_instructions=raster)


def main():
    root = ROOT/'data/tests'
    reports, programs = {}, {}
    for name in ('mux-retained-plan', 'mux-retained-video'):
        r = json.loads((root/name/'report.json').read_text())
        assert r['passed'] and r['rom_sha256'] == h(source_rom())
        assert all(h(ROOT/p) == v for p, v in r['sources'].items())
        assert all(h(p) == v for p, v in r.get('dependencies', {}).items())
        assert all(h(p) == v for p, v in r['bindings'].items())
        elf = root/name/(name+'.elf')
        assert h(elf) == r['fixture_elf_sha256']
        code, raw = binary(elf), elf.with_suffix('.uze').read_bytes()
        assert raw[0x199] == 4 and len(code) == struct.unpack_from('<I', raw, 8)[0] <= 61440
        assert raw[512:512+len(code)] == code and zlib.crc32(code) == struct.unpack_from('<I', raw, 334)[0]
        assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert struct.unpack_from('<I', raw, 405)[0] == len(raw)-0xf200
        assert h(elf.with_suffix('.uze')) == h(root/name/'run/fixture.uze') == r['fixture_uze_sha256']
        reports[name], programs[name] = r, len(code)
    cold, video = reports.values()
    assert cold['cases'] == len(cold['results']) == 30 and cold['chained_updates'] == 5 and len(cold['errors']) == 9
    assert all(r['status'] == 1 for r in cold['errors'])
    assert video['cases'] == len(video['results']) == 24 and video['native_fields'] == 46
    assert video['native_pixel_checks'] == 2826240 and video['cache_checkpoints'] == 1380 and video['emphasis_rejections'] == 1
    prior = json.loads((root/'mux-complete-plan/report.json').read_text())
    originals = {r['name']: r for r in prior['results']}
    seen = {}
    for row in cold['results']:
        assert h(ROOT/row['source']) == row['source_sha256']
        assert h(ROOT/row['snapshot']) == row['snapshot_sha256']
        field = (ROOT/row['source']).read_bytes()
        chosen = plan(field)
        gold = bytearray(package(field, chosen))
        gold[4], gold[54] = 2, int(chosen['refill_bytes'] != 0)
        assert (ROOT/row['plan_file']).read_bytes() == gold
        assert h(ROOT/row['plan_file']) == row['plan_sha256'] == originals[row['name']]['plan_sha256']
        seen[row['name']] = row
    for row in video['results']:
        assert h(ROOT/row['source']) == row['source_sha256']
        assert h(ROOT/row['plan_file']) == row['plan_sha256'] == seen[row['name']]['plan_sha256']
        assert row['native_fields'] == (0 if row['unsupported_emphasis'] else 2)
        assert len(row['native_init_update_plan_dispatch_cycles']) == 3
        if row['native_fields']:
            assert row['line_clocks'] == 1820 and row['field_clocks'] == 476840
    proof = instruction_bindings(root)
    previous = root/'sparse-retained-summary.json'
    preceding = json.loads(previous.read_text())
    assert preceding['passed'] and preceding['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    binding = root/'stream-runtime/current-binding.json'
    current = json.loads(binding.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True, scope=__doc__, tool_sha256=h(Path(__file__)),
        reports={name: h(root/name/'report.json') for name in reports}, program_bytes=programs,
        preceding_summary_sha256=h(previous), qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        native_instruction_bindings=proof, complete_native_plans=30, chained_updates=5, retained_rejections=9,
        native_fields=46, native_pixel_checks=2826240, cache_checkpoints=1380, emphasis_rejections=1,
        retained_plan_clocks=[min(r['plan_cycles'] for r in cold['results']), max(r['plan_cycles'] for r in cold['results'])],
        native_retained_updates_feed_raster=True, host_packets_supplied=False, host_plans_supplied=False,
        incremental_plan_allocation_implemented=False, live_update_deadline_qualified=False,
        production_deadline_qualified=False, full_game_fit_qualified=False, source_audio_controls_qualified=False,
        physical_board_qualified=False, gameplay_integrated=False, uzenet_implemented=False,
        current_build_binding_sha256=h(binding), normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'mux-retained-summary.json', json.dumps(result, indent=2)+'\n')
    print('PASS: native retained updates through 30 complete plans and 46 raster fields; live scheduling/gameplay remain open')


if __name__ == '__main__':
    main()
