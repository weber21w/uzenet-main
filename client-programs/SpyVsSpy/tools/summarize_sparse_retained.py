#!/usr/bin/env python3
"""Bind native retained images and source-history-driven selective updates.

Retained packets are built and changed on AVR without host packet/mask inputs.
They are not yet published through the live raster, integrated with source-time
gameplay/audio/Uzenet or qualified against production timing/full-game memory.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
from unittest.mock import patch
import zlib
from rom import ROOT, source_rom, write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary, symbols
from summarize_sparse_cell import compiled_section


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    directory = root/'sparse-retained'
    report_path = directory/'report.json'
    r = json.loads(report_path.read_text())
    assert r['passed'] and r['rom_sha256'] == h(source_rom())
    assert all(h(ROOT/p) == v for p, v in r['sources'].items())
    assert all(h(p) == v for p, v in r['bindings'].items())
    assert r['cases'] == len(r['results']) == 33 and r['rows_checked'] == 15840
    assert r['source_pixel_comparison_pairs'] == 2027520
    assert r['minimum_addressable_spi_bytes'] == r['output_end'] == 0x28120
    assert r['fixture_spi_banks'] == 4
    assert not r['host_packets_supplied'] and not r['host_dirty_masks_supplied']
    assert len(r['decoder_cases']) == 16 and len(r['errors']) == 53
    for row in r['results']:
        path = ROOT/row['archive']
        assert h(path) == row['archive_sha256'] and path.stat().st_size == 0x8120
        assert row['rows_checked'] == 480 and 0 <= row['updated_rows'] <= 240
    elf = directory/'sparse-retained.elf'
    assert h(elf) == r['fixture_elf_sha256'] and h(directory/'fixture.properties') == r['properties_sha256']
    code, raw = binary(elf), elf.with_suffix('.uze').read_bytes()
    assert raw[0x199] == 4
    assert len(code) == struct.unpack_from('<I', raw, 8)[0] <= 61440
    assert raw[512:512+len(code)] == code and zlib.crc32(code) == struct.unpack_from('<I', raw, 334)[0]
    assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert struct.unpack_from('<I', raw, 405)[0] == len(raw)-0xf200
    assert h(elf.with_suffix('.uze')) == h(directory/'run/fixture.uze') == r['fixture_uze_sha256']
    syms = symbols(elf)
    assert syms['spy_sparse_oam'] == 0x8002a0 and syms['mux_prepare_workspace'] == 0x800400
    assert syms['__bss_end'] <= 0x800400 and syms['_end'] == 0x801000
    proof_dir = directory/'proof'
    proof_dir.mkdir(exist_ok=True)
    proofs = {}
    for stem, names, reference in (
        ('sparse_retained', ('spy_sparse_retained_init', 'spy_sparse_retained_update'), elf),
        ('sparse_dirty_field', ('spy_sparse_dirty_field',), root/'sparse-dirty-field/sparse-dirty-field.elf'),
        ('sparse_oam_cell', ('spy_sparse_oam_cell',), root/'sparse-cell/sparse-cell.elf'),
        ('sparse_row_admit', ('spy_sparse_row_admit',), root/'sparse-cell/sparse-cell.elf'),
        ('sparse_patch_row', ('spy_sparse_patch_row', 'spy_sparse_patch_encode'), root/'sparse-cell/sparse-cell.elf'),
        ('sparse_decode', ('spy_sparse_decode',), elf),
    ):
        obj = proof_dir/(stem+'.o')
        subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-g', '-x', 'assembler-with-cpp',
                        '-c', str(ROOT/'src'/(stem+'.S')), '-o', str(obj)], cwd=ROOT/'default', check=True)
        if stem == 'sparse_decode':
            # The assembler's private LUT has no surviving ELF symbol. Locate
            # its complete 257 source bytes uniquely in the executed .text,
            # then resolve its two LDI relocations against that actual address.
            vertices = binary(obj, '.progmem.spy_sparse_decoding')
            assert vertices == (ROOT/'data/sparse/pair-vertices.bin').read_bytes()
            at = code.find(vertices)
            assert at >= 0 and code.find(vertices, at+1) < 0
            def decoder_symbols(path):
                s = symbols(path)
                if Path(path) == elf:
                    s['.progmem.spy_sparse_decoding'] = at
                return s
            with patch('summarize_queue_video.symbols', decoder_symbols):
                proof = raster_instructions(elf, elf, obj, names, False)
        else:
            proof = raster_instructions(reference, elf, obj, names, False)
        for name in names:
            compiled_section(obj, name, proof[name])
        proofs.update(proof)
    previous = root/'sparse-dirty-field-summary.json'
    preceding = json.loads(previous.read_text())
    assert preceding['passed'] and preceding['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    binding = root/'stream-runtime/current-binding.json'
    current = json.loads(binding.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True, scope=__doc__, tool_sha256=h(Path(__file__)), report_sha256=h(report_path),
        preceding_summary_sha256=h(previous), qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        native_instruction_bindings=proofs, source_pairs=33, rows_checked=15840,
        source_pixel_comparison_pairs=2027520, decoder_pair_code_cases=16, invalid_cases=53,
        retained_base=0x20000, retained_slots=0x20020, source_nt_history=0x27820,
        source_oam_history=0x28020, exclusive_end=0x28120, minimum_addressable_spi_bytes=0x28120,
        tested_spi_banks=4, workspace_bytes=278, row_slot_bytes=128, program_bytes=len(code),
        init_clocks=[min(x['init_cycles'] for x in r['results']), max(x['init_cycles'] for x in r['results'])],
        update_clocks=[min(x['update_cycles'] for x in r['results']), max(x['update_cycles'] for x in r['results'])],
        host_packets_supplied=False, host_dirty_masks_supplied=False, native_retained_image_updates_implemented=True,
        incremental_field_publication_implemented=False, production_deadline_qualified=False,
        full_game_fit_qualified=False, gameplay_integrated=False, source_audio_qualified=False,
        physical_board_qualified=False, uzenet_implemented=False,
        current_build_binding_sha256=h(binding), normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'sparse-retained-summary.json', json.dumps(result, indent=2)+'\n')
    print('PASS: native retained image initialization and source-driven updates; raster publication/gameplay remain open')


if __name__ == '__main__':
    main()
