#!/usr/bin/env python3
"""Bind the partial SPI receiver's native timing, beam and allocation evidence.

Received bytes go to a shadow buffer; they do not feed the pixel kernel yet.
This report does not qualify full-field streaming, audible output or gameplay.
"""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import tempfile
from rom import ROOT, write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def cartridge(directory, stem, report):
    elf = directory / (stem + '.elf')
    uze = elf.with_suffix('.uze')
    assert h(elf) == report['fixture_elf_sha256']
    if 'fixture_uze_sha256' in report:
        assert h(uze) == report['fixture_uze_sha256']
    with tempfile.TemporaryDirectory(prefix='spy-prefetch-proof-') as temporary:
        binary = Path(temporary) / 'program.bin'
        subprocess.run(['avr-objcopy', '-O', 'binary', str(elf), str(binary)], check=True)
        program = binary.read_bytes()
    raw = uze.read_bytes()
    assert raw[512:512+len(program)] == program
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    return h(uze)


def main():
    directory = ROOT/'data/tests'
    reports = {}
    for name in ('sparse-receiver/report.json', 'sparse-prefetch-18/report.json',
                 'sparse-prefetch-17/probe.json', 'prefetch-resident-budget/report.json'):
        r = json.loads((directory/name).read_text())
        assert all(h(ROOT/p) == digest for p, digest in r['sources'].items()), ('Stale sources', name)
        assert all(h(p) == digest for p, digest in r.get('dependencies', {}).items()), ('Stale dependencies', name)
        reports[name] = r
    receiver, raster, negative, budget = reports.values()
    assert receiver['passed'] and raster['passed'] and budget['passed']
    assert receiver['calls'] == len(receiver['results']) == 1130
    valid = [r for r in receiver['results'] if 1 <= r['count'] <= 100]
    assert len(valid) == 1115
    assert all(r['status'] == 0 and r['function_cycles'] == 18*r['count']+8 for r in valid)
    assert all(r['status'] == 1 for r in receiver['results'] if not 1 <= r['count'] <= 100)
    assert receiver['continuous_chain_replays'] == 3
    assert receiver['source_ram_bytes_preserved'] == 2048 and receiver['lut_bytes_preserved'] == 1025
    assert receiver['external_memory_unchanged']
    assert raster['spacing'] == 18 and raster['received_bytes_checked'] == 122400
    assert raster['capture_line_clock'] == negative['capture_line_clock'] == 1810
    assert raster['beam_pixels'] == 1843200 and len(raster['results']) == 15
    assert not raster['mismatches'] and raster['source_ram_preserved'] and raster['external_stream_unchanged']
    assert not negative['passed'] and negative['spacing'] == 17 and negative['mismatches']
    edges = [dict(clock=2, high=0), dict(clock=144, high=1)]
    for report in (raster, negative):
        assert report['baseline_hsync'] == dict(cycles=159, sync_edges=edges, spi_read_cycles=[])
        assert report['prefetch_hsync'] == dict(cycles=159, sync_edges=edges,
            spi_read_cycles=[2+i*report['spacing'] for i in range(8)]+[146])
        assert h(directory/'sparse-pixels/report.json') == report['baseline_report_sha256']
        for row in report['results']:
            assert h(directory/f"sparse-prefetch-{report['spacing']}"/row['name']/'fixture.uze') == report['fixture_uze_sha256']
    assert h(directory/'sparse-resident-budget/report.json') == budget['baseline_report_sha256']
    spiram = [p for p in budget['compile_sources'] if Path(p).name == 'spiram.s']
    assert len(spiram) == 1 and h(ROOT/spiram[0]) == receiver['kernel_spiram_sha256']
    assert h(directory/'prefetch-resident-budget/prefetch-resident-budget.elf') == budget['fixture_elf_sha256']
    assert budget['sram_sections_disjoint']
    ranges = sorted(budget['sram_sections'].values())
    assert all(0x100 <= start < end <= 0x1100 for start, end in ranges)
    assert all(left[1] <= right[0] for left, right in zip(ranges, ranges[1:]))
    allocated = sum(end-start for start, end in ranges)+sum(budget['excluded_caller_buffers'].values())
    assert allocated == budget['diagnostic_and_caller_sram_bytes']
    assert 4096-allocated == budget['remaining_before_final_services_and_stack']
    cartridges = {}
    for name, stem, report in (('sparse-receiver', 'sparse-receiver', receiver),
                               ('sparse-prefetch-18', 'sparse-prefetch', raster),
                               ('sparse-prefetch-17', 'sparse-prefetch', negative)):
        cartridges[name] = cartridge(directory/name, stem, report)
    parent_path = directory/'sparse-pixel-summary.json'
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and h(directory/'sparse-pixels/report.json') == parent['report_sha256']
    current_path = directory/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    assert h(ROOT/'default/SpyVsSpy.elf') == current['current_elf_sha256']
    assert h(current_path) == parent['current_build_binding_sha256']
    assert not raster['full_field_streaming_implemented'] and not raster['audio_uart_integrated']
    assert not budget['full_game_sram_allocation_qualified'] and not budget['production_deadline_qualified']
    result = dict(passed=True, scope=__doc__, receiver_calls=1130, receiver_chain_replays=3,
        receiver_spacing_clocks=18, maximum_block_function_cycles=1808,
        raster_cases=15, raster_received_bytes=122400, raster_beam_pixels=1843200,
        receives_per_visible_line=17, sync_receives=9, front_receives=6, tail_receives=2,
        hsync_function_cycles=159, sync_edges=edges, premature_spacing_17_rejected=True,
        reports={name:h(directory/name) for name in reports}, fixture_cartridges=cartridges,
        pixel_summary_sha256=h(parent_path), current_build_binding_sha256=h(current_path),
        normal_uze_sha256=current['uze_sha256'], tool_sha256=h(Path(__file__)),
        qualification_makefile_sha256=h(ROOT/'default/Makefile.sparse-prefetch'),
        partial_program_bytes=budget['fixture_program_bytes'],
        diagnostic_and_caller_sram_bytes=allocated, remaining_before_final_services_and_stack=4096-allocated,
        full_field_streaming_implemented=False, received_bytes_feed_pixels=False,
        physical_nes_geometry_qualified=False, audio_uart_integrated=False,
        production_gameplay_integrated=False, full_game_sram_allocation_qualified=False)
    write_if_changed(directory/'sparse-prefetch-summary.json', json.dumps(result, indent=2)+'\n')
    print('PASS: bounded receiver, seventeen-byte raster slots, negative timing probe and disjoint partial SRAM allocation')


if __name__ == '__main__':
    main()
