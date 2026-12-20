#!/usr/bin/env python3
"""Bind banked NMI contracts, optional compact source code and resident sizing.

These are separate executable tests and a partial, non-runnable size link.
They do not establish a resident full-game fit, production source-clock
placement, raster deadlines, physical audio, local gameplay or networking.
"""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT, source_rom, write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    names = ('nmi-banked', 'banked-ppu', 'nmi-banked-compact',
             'mainloop-compact', 'mainloop-factored', 'compact-helpers', 'mux-game-budget')
    reports = {}
    bindings = {}
    for name in names:
        path = ROOT / 'data/tests' / name / 'report.json'
        report = json.loads(path.read_text())
        assert report['passed'], name
        assert report['rom_sha256'] == h(source_rom()), (name, 'ROM')
        for source, digest in report['sources'].items():
            assert h(ROOT / source) == digest, (name, 'stale source', source)
        reports[name] = report
        bindings[str(path.relative_to(ROOT))] = h(path)
        # Size audit binds each ELF separately; other tests name their fixture.
        if 'fixture_elf_sha256' in report:
            assert h(path.parent / (name + '.elf')) == report['fixture_elf_sha256'], (name, 'ELF')
        if 'fixture_uze_sha256' in report:
            assert h(path.parent / (name + '.uze')) == report['fixture_uze_sha256'], (name, 'UZE')
    a, b = reports['nmi-banked'], reports['nmi-banked-compact']
    for r in (a, b):
        assert r['calls'] == 3914 and r['native_calls'] == 7828
        assert r['device_events'] == 43617 and r['captured_inputs'] == 1192
        assert r['live_source_hot_bytes'] == 416 and r['dma_scratch_bytes'] == 16
        assert r['device_apis']['cases'] == 380 and r['device_apis']['snapshot_replays'] == 379
        assert r['interrupt_sreg_values_tested'] == list(range(256))
        assert r['hot_spi_poisoned'] and not r['production_source_clock_integrated']
    for key in ('state_and_output_sha256', 'bus_timestamp_feed_sha256', 'primary_command_stream_sha256'):
        assert a[key] == b[key], ('compact NMI changed source results', key)
    for name in ('mainloop-compact', 'mainloop-factored'):
        assert reports[name]['cases'] == 1075, (name, 'full corpus required')
    assert reports['mainloop-compact']['vectors_sha256'] == reports['mainloop-factored']['vectors_sha256']
    assert reports['mainloop-compact']['results'] == reports['mainloop-factored']['results']
    ppu = reports['banked-ppu']
    assert ppu['physical_reads'] == 131072 and ppu['canonical_ram_reference_reads'] == 2048
    helper = reports['compact-helpers']
    assert helper['pointer_comparisons'] == 524288 and helper['inline_data_calls'] == 556
    budget = reports['mux-game-budget']
    for record in budget['objects']:
        assert h(record['object']) == record['object_sha256'], record['object']
    for record in budget['factored_sources']:
        assert h(record['generated_path']) == record['generated_sha256']
        for path, digest in record['dependencies'].items():
            assert h(path) == digest, ('stale preprocessor input', path)
    for objects in budget['candidate_objects'].values():
        for path, digest in objects.items(): assert h(path) == digest, ('stale object', path)
    sizes = {}
    for candidate in budget['candidates']:
        elf = ROOT / 'data/tests/mux-game-budget' / (candidate['name'] + '.elf')
        assert h(elf) == candidate['elf_sha256']
        assert not candidate['packaged']
        sizes[candidate['name']] = candidate['program_bytes']
    padding_path = ROOT / 'data/tests/mux-hot-padding/report.json'
    padding = json.loads(padding_path.read_text())
    assert padding['passed'] and padding['native_fields'] == 64 and padding['watched_bytes'] == 255
    assert padding['watched_begin'] == 0xf01 and padding['watched_end'] == 0x1000
    assert padding['source_sha256'] == h(ROOT / 'tools/check_mux_hot_padding.py')
    for path, digest in padding['inputs'].items(): assert h(ROOT / path) == digest, path
    bindings[str(padding_path.relative_to(ROOT))] = h(padding_path)
    assert not budget['full_game_fit_qualified'] and not budget['gameplay_integrated']
    report = dict(passed=True, scope=__doc__, rom_sha256=h(source_rom()), reports=bindings,
        source_hot_bytes=416, dma_scratch_bytes=16,
        full_nmi_scenarios_per_abi=3914, native_nmi_calls_per_abi=7828,
        device_api_cases_per_abi=380, canonical_coherence_reads=131072,
        mainloop_cases_per_size_form=1075, pointer_sreg_comparisons=524288,
        inline_address_contract_calls=556, resident_program_bytes=sizes, program_limit=61440,
        upper_lut_padding_fields=64, upper_lut_padding_accesses=0,
        native_nmi_body_cycles={name:dict(minimum=reports[name]['native_body_cycles_min'],
            maximum=reports[name]['native_body_cycles_max']) for name in ('nmi-banked','nmi-banked-compact')},
        source_abi_only_nmi_qualified=True, factored_nmi_audio_qualified=False,
        production_source_clock_integrated=False, complete_game_fit_qualified=False,
        source_prologue_hardware_irq_qualified=False, live_gameplay_integrated=False,
        normal_package_changed=False, bootlib_overlays_used=False,
        tool_sha256=h(Path(__file__)))
    write_if_changed(ROOT / 'data/tests/banked-integration-summary.json', json.dumps(report, indent=2) + '\n')
    print('PASS: banked NMI/coherence, compact source contracts, full main-loop corpora and partial size link')


if __name__ == '__main__':
    main()
