#!/usr/bin/env python3
"""Bind field-wide native invalidation, original-source changes and row parity.

These are whole-field comparison costs. They do not include incremental raster
allocation/publication, game logic, original source scheduling or audio/UART.
The default deployable game remains the static title/options/room checkpoint.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import zlib
from rom import ROOT, source_rom, write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary, symbols
from summarize_sparse_cell import compiled_section


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    directory = root/'sparse-dirty-field'
    path = directory/'report.json'
    report = json.loads(path.read_text())
    assert report['passed'] and report['rom_sha256'] == h(source_rom())
    assert all(h(ROOT/p) == v for p, v in report['sources'].items())
    assert all(h(p) == v for p, v in report['bindings'].items())
    assert report['cases'] == len(report['results']) == 33
    assert report['native_calls'] == 68 and report['invalid_calls'] == len(report['rejections']) == 5
    assert report['rows_checked'] == 7920 and report['cells_checked'] == 253440
    assert report['workspace_bytes'] == 112 and report['output_bytes'] == 960
    assert not report['host_dirty_masks_supplied'] and report['native_field_invalidation_implemented']
    for row in report['results']:
        archive = ROOT/row['archive']
        assert h(archive) == row['archive_sha256'] and archive.stat().st_size == 960
        assert row['marked_cells'] == sum(b.bit_count() for b in archive.read_bytes())
        assert 0 <= row['required_cells'] <= row['marked_cells'] <= 7680
        assert row['rows'] == 240 and row['cells_checked'] == 7680
        assert row['field_cycles'] < row['row_batch_cycles']
    assert all(r['status'] == 2 for r in report['rejections'])
    elf = directory/'sparse-dirty-field.elf'
    assert h(elf) == report['fixture_elf_sha256']
    code, raw = binary(elf), elf.with_suffix('.uze').read_bytes()
    assert len(code) == struct.unpack_from('<I', raw, 8)[0] <= 61440
    assert raw[512:512+len(code)] == code
    assert zlib.crc32(code) == struct.unpack_from('<I', raw, 334)[0]
    assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert struct.unpack_from('<I', raw, 405)[0] == len(raw)-0xf200
    assert h(elf.with_suffix('.uze')) == h(directory/'run/fixture.uze') == report['fixture_uze_sha256']
    syms = symbols(elf)
    assert syms['spy_sparse_oam'] == 0x8002a0 and syms['mux_prepare_workspace'] == 0x800400
    assert syms['__bss_end'] <= 0x800400 and syms['_end'] == 0x801000
    proof_dir = directory/'proof'
    proof_dir.mkdir(exist_ok=True)
    proofs = {}
    for stem, name, reference in (
        ('sparse_dirty_field', 'spy_sparse_dirty_field', elf),
        ('sparse_dirty_row', 'spy_sparse_dirty_row', root/'sparse-dirty/sparse-dirty.elf'),
    ):
        obj = proof_dir/(stem+'.o')
        subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-g', '-x', 'assembler-with-cpp',
                        '-c', str(ROOT/'src'/(stem+'.S')), '-o', str(obj)], cwd=ROOT/'default', check=True)
        proof = raster_instructions(reference, elf, obj, (name,), False)
        compiled_section(obj, name, proof[name])
        proofs.update(proof)
    previous = root/'sparse-cell-summary.json'
    preceding = json.loads(previous.read_text())
    assert preceding['passed'] and preceding['tool_sha256'] == h(ROOT/'tools/summarize_sparse_cell.py')
    assert preceding['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    binding = root/'stream-runtime/current-binding.json'
    current = json.loads(binding.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    rows = report['results']
    ratios = [r['row_batch_cycles']/r['field_cycles'] for r in rows]
    result = dict(passed=True, scope=__doc__, tool_sha256=h(Path(__file__)),
        report_sha256=h(path), preceding_summary_sha256=h(previous),
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'), native_instruction_bindings=proofs,
        source_pairs=33, native_field_calls=68, native_row_masks_compared=7920,
        source_cells_compared=253440, source_pixel_comparison_pairs=2027520,
        invalid_output_ranges=5, output_bytes=960, workspace_bytes=112, program_bytes=len(code),
        field_comparison_clocks=[min(r['field_cycles'] for r in rows), max(r['field_cycles'] for r in rows)],
        old_row_batch_clocks=[min(r['row_batch_cycles'] for r in rows), max(r['row_batch_cycles'] for r in rows)],
        comparison_speedup=[min(ratios), max(ratios)], native_field_invalidation_implemented=True,
        incremental_field_publication_implemented=False, production_deadline_qualified=False,
        full_game_fit_qualified=False, source_audio_qualified=False, gameplay_integrated=False,
        physical_board_qualified=False, uzenet_implemented=False,
        current_build_binding_sha256=h(binding), normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'sparse-dirty-field-summary.json', json.dumps(result, indent=2)+'\n')
    print('PASS: native one-pass field invalidation and all 7920 row masks; field publication/gameplay remain open')


if __name__ == '__main__':
    main()
