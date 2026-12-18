#!/usr/bin/env python3
"""Bind selected-cell composition, admission caching and retained-row updates.

Retained-row tests cover both host-reference masks and AVR-derived masks. Native
comparison does not yet republish incremental raster fields, meet a game
deadline or integrate the gameplay loop. The deployable game remains static.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import subprocess
import zlib
from rom import ROOT, source_rom, write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary, symbols


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def compiled_section(obj, name, proof):
    """Also bind fixed instruction bits to the freshly compiled source object.

    raster_instructions validates executed relocation destinations. Mask those
    same fields in the object; every remaining instruction bit must match too.
    These routines each occupy their named section, starting at offset zero.
    """
    section = '.text.'+name
    code = bytearray(binary(obj, section))
    for line in subprocess.check_output(['avr-objdump', '-r', '-j', section, str(obj)], text=True).splitlines():
        if not re.match(r'^[0-9a-f]{8}\s+R_AVR_', line):
            continue
        offset, kind, _ = line.split()
        offset = int(offset, 16)
        opcode = int.from_bytes(code[offset:offset+2], 'little')
        if kind == 'R_AVR_16':
            code[offset:offset+2] = bytes(2)
        elif kind == 'R_AVR_CALL':
            code[offset:offset+4] = bytes.fromhex('0e940000')
        else:
            masks = {'R_AVR_LO8_LDI_NEG': 0xf0f0, 'R_AVR_HI8_LDI_NEG': 0xf0f0,
                     'R_AVR_LO8_LDI': 0xf0f0, 'R_AVR_HI8_LDI': 0xf0f0,
                     'R_AVR_13_PCREL': 0xf000, 'R_AVR_7_PCREL': 0xfc07}
            code[offset:offset+2] = (opcode & masks[kind]).to_bytes(2, 'little')
    assert len(code) == proof['bytes']
    assert sha256(code).hexdigest() == proof['normalized_instruction_sha256'], (name, 'compiled source differs')
    proof['fresh_compiled_object_sha256'] = h(obj)
    proof['fixed_instruction_bits_match_source'] = True


def main():
    root = ROOT/'data/tests'
    reports, programs = {}, {}
    for name in ('sparse-cell', 'sparse-cell-errors', 'sparse-patch', 'sparse-dirty'):
        r = json.loads((root/name/'report.json').read_text())
        assert r['passed'] and r['rom_sha256'] == h(source_rom())
        assert all(h(ROOT/p) == v for p, v in r['sources'].items())
        assert all(h(p) == v for p, v in r.get('bindings', {}).items())
        elf = root/name/(name+'.elf')
        assert h(elf) == r['fixture_elf_sha256']
        code, raw = binary(elf), elf.with_suffix('.uze').read_bytes()
        assert len(code) == struct.unpack_from('<I', raw, 8)[0] <= 61440
        assert raw[512:512+len(code)] == code
        assert zlib.crc32(code) == struct.unpack_from('<I', raw, 334)[0]
        assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert struct.unpack_from('<I', raw, 405)[0] == len(raw)-0xf200
        assert h(elf.with_suffix('.uze')) == h(root/name/'run/fixture.uze') == r['fixture_uze_sha256']
        programs[name], reports[name] = len(code), r
    cells, errors, patch, dirty = reports.values()
    assert cells['cases'] == len(cells['results']) == 24
    assert cells['cells_checked'] == 184320 and cells['pixel_checks'] == 1474560
    assert cells['individual_probes'] == len(cells['probes']) == 768
    assert len(cells['row_probes']) == 312
    assert cells['row_metadata_bytes'] == 12 and cells['workspace_bytes'] == 278
    for row in cells['results']:
        assert h(ROOT/row['source']) == row['source_sha256']
        path = ROOT/row['archive']
        assert h(path) == row['archive_sha256'] and path.stat().st_size == 240*273
        assert row['cells'] == 7680 and row['pixels'] == 61440
    assert errors['cases'] == len(errors['results']) == 539
    assert all(r['status'] == 2 for r in errors['results'])
    assert patch['pairs'] == 15 and patch['cases'] == len(patch['results']) == 225
    assert patch['native_calls'] == 450
    assert patch['updated_cells_checked'] == sum(r['updated_cells'] for r in patch['results']) == 2165
    assert patch['zero_mask_cases'] == sum(r['dirty_mask'] == 0 for r in patch['results']) == 112
    assert all(r['updated_cells'] == r['dirty_mask'].bit_count() for r in patch['results'])
    assert dirty['pairs'] == 33 and dirty['cases'] == len(dirty['results']) == 561
    assert dirty['native_calls'] == 1122 and dirty['invalid_calls'] == len(dirty['rejections']) == 32
    assert not dirty['host_dirty_masks_supplied'] and dirty['native_dirty_tracking_implemented']
    assert all(r['required_mask'] & ~r['native_mask'] == 0 for r in dirty['results'])
    assert all(r['updated_cells'] == r['native_mask'].bit_count() for r in dirty['results'])
    proof_dir = root/'sparse-cell/proof'
    proof_dir.mkdir(exist_ok=True)
    proofs, inherited = {}, {}
    for stem, names in (
        ('sparse_oam_cell', ('spy_sparse_oam_cell',)),
        ('sparse_row_admit', ('spy_sparse_row_admit',)),
        ('sparse_patch_row', ('spy_sparse_patch_row', 'spy_sparse_patch_encode')),
    ):
        obj = proof_dir/(stem+'.o')
        subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-g', '-x', 'assembler-with-cpp',
                        '-c', str(ROOT/'src'/(stem+'.S')), '-o', str(obj)], cwd=ROOT/'default', check=True)
        # Both cell entry points share .text.spy_sparse_oam_cell; bind its whole
        # section, including cached-entry validation and common pixel code.
        proofs.update(raster_instructions(root/'sparse-cell/sparse-cell.elf',
            root/'sparse-patch/sparse-patch.elf', obj, names, False))
        for name in names:
            compiled_section(obj, name, proofs[name])
        # The dirty fixture calls raw patch + encoder explicitly, so the
        # redundant patch-and-encode wrapper is removed by section GC there.
        dirty_names = tuple(n for n in names if n != 'spy_sparse_patch_encode')
        inherited.update(raster_instructions(root/'sparse-cell/sparse-cell.elf',
            root/'sparse-dirty/sparse-dirty.elf', obj, dirty_names, False))
    obj = proof_dir/'sparse_dirty_row.o'
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-g', '-x', 'assembler-with-cpp',
                    '-c', str(ROOT/'src/sparse_dirty_row.S'), '-o', str(obj)], cwd=ROOT/'default', check=True)
    # The new detector has one native test link. Validate all its relocations
    # against that executed ELF and retain its instruction digest for consumers;
    # inherited compositor bodies above are compared across distinct test links.
    detector = raster_instructions(root/'sparse-dirty/sparse-dirty.elf',
        root/'sparse-dirty/sparse-dirty.elf', obj, ('spy_sparse_dirty_row',), False)
    compiled_section(obj, 'spy_sparse_dirty_row', detector['spy_sparse_dirty_row'])
    syms = symbols(root/'sparse-cell/sparse-cell.elf')
    assert syms['spy_sparse_oam'] == 0x8002a0
    assert syms['mux_prepare_workspace'] == 0x800400
    assert syms['__bss_end'] <= 0x800400 and syms['_end'] == 0x801000
    def span(rows, key):
        values = [r[key] for r in rows]
        return [min(values), max(values)]
    previous = root/'mux-complete-summary.json'
    preceding = json.loads(previous.read_text())
    assert preceding['passed'] and preceding['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    binding = root/'stream-runtime/current-binding.json'
    current = json.loads(binding.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    captured = [r for r in cells['probes'] if r['name'].startswith('captured-')]
    result = dict(passed=True, scope=__doc__, tool_sha256=h(Path(__file__)),
        reports={name: h(root/name/'report.json') for name in reports}, program_bytes=programs,
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'), preceding_summary_sha256=h(previous),
        native_linked_instructions=proofs, dirty_link_inherited_instructions=inherited,
        executed_detector_instruction_binding=detector, source_cases=24, native_cells_checked=184320,
        pixel_identity_opacity_ownership_checks=1474560, admission_metadata_rows=5760,
        individual_cell_probes=768, whole_row_cost_probes=312, invalid_calls=539,
        retained_row_cases=225, retained_row_native_calls=450, updated_cells_checked=2165,
        unchanged_rows=112, cached_cell_clocks=span(cells['probes'], 'cached_cycles'),
        captured_cached_cell_clocks=span(captured, 'cached_cycles'),
        whole_row_clocks=span(cells['row_probes'], 'whole_row_cycles'),
        raw_patch_clocks=span(patch['results'], 'raw_patch_cycles'),
        encoded_patch_clocks=span(patch['results'], 'encoded_patch_cycles'),
        native_dirty_pairs=33, native_dirty_row_cases=561, native_dirty_row_calls=1122,
        native_dirty_invalid_calls=32, native_dirty_comparison_clocks=span(dirty['results'], 'comparison_cycles'),
        native_dirty_and_raw_patch_clocks=span(dirty['results'], 'raw_cycles'),
        previous_descriptor_bytes=8, disposable_dirty_workspace_bytes=84,
        row_admission_bytes=12, dirty_mask_bytes=4, workspace_bytes=278,
        native_selected_cell_composition_implemented=True, native_row_admission_cache_implemented=True,
        native_retained_row_patch_implemented=True, native_dirty_tracking_implemented=True,
        incremental_field_publication_implemented=False, production_deadline_qualified=False,
        full_game_fit_qualified=False, physical_board_qualified=False, gameplay_integrated=False,
        uzenet_implemented=False, current_build_binding_sha256=h(binding), normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'sparse-cell-summary.json', json.dumps(result, indent=2)+'\n')
    print('PASS: native selected cells, source-derived dirty masks and retained-row patches; field updates/gameplay remain open')


if __name__ == '__main__':
    main()
