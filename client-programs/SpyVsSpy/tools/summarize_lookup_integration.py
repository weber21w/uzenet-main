#!/usr/bin/env python3
"""Bind cached-PRG lookup and native branch-size changes to original execution.

The size link remains partial and supplies trapping source services. The
default package remains the static room checkpoint. Full-game resident fit,
source clock, live raster, IRQ/stack bounds and rollback remain unqualified.
"""
from hashlib import sha256
import json
from pathlib import Path
from native_short_branches import verify as verify_branches
from verify_native_hot import verify as verify_hot
from verify_native_outline_extended import verify as verify_outline
from rom import ROOT, Rom, source_rom, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def check_lookup(path):
    r = json.loads(path.read_text()); rom = Rom.read(source_rom())
    assert r['tool_sha256'] == h(ROOT/'tools/generate_rom_lookup_sources.py')
    assert r['rom_sha256'] == rom.digest and r['payload_sha256'] == h(r['payload'])
    assert r['header_sha256'] == h(ROOT/'src/rom_lookups.h')
    assert r['helper_sha256'] == h(ROOT/'src/rom_lookups.S')
    assert r['storage_metadata_sha256'] == h(ROOT/'data/storage.inc')
    payload = Path(r['payload']).read_bytes(); offset = r['prg_payload_offset']
    assert payload[offset:offset+32768] == rom.prg
    total = count = 0
    for source in r['sources']:
        assert h(source['source']) == source['source_sha256']
        assert h(source['generated']) == source['generated_sha256']
        count += source['lpm_sites']
        for table in source['tables']:
            raw = Path(table['extracted']).read_bytes(); cpu = table['source_cpu_address']; size = table['bytes']
            assert len(raw) == size and h(table['extracted']) == table['sha256']
            assert table['rom_file_offset'] == 16+cpu-0x8000
            assert table['spi_address'] == offset+cpu-0x8000
            assert raw == rom.prg[cpu-0x8000:cpu-0x8000+size]
            assert raw == payload[table['spi_address']:table['spi_address']+size]
            total += size
    assert total == r['duplicate_resident_data_bytes'] == 898 and count == 12
    assert not r['appended_payload_changed'] and not r['executable_code_external']


def check_base(directory, metadata):
    r = json.loads(metadata.read_text())
    assert r['tool_sha256'] == h(ROOT/'tools/build_lookup.py')
    for path, digest in r['tool_dependencies'].items(): assert h(ROOT/path) == digest, path
    for record in r['original_objects']:
        for key in ('source', 'compiled_source', 'object'): assert h(record[key]) == record[key+'_sha256'], record[key]
        for preprocessed in record['preprocess']:
            assert preprocessed['generator_sha256'] == h(ROOT/'tools/generate_compact_native.py')
            for path, digest in preprocessed['dependencies'].items(): assert h(path) == digest, path
    for path, digest in r['selected_objects'].items(): assert h(path) == digest, path
    assert r['lookup_manifest_sha256'] == h(directory/'lookups/manifest.json')
    assert r['hot_manifest_sha256'] == h(directory/'hot/manifest.json')
    assert r['outline_manifest_sha256'] == h(directory/'outlined/manifest.json')
    check_lookup(directory/'lookups/manifest.json')
    return dict(hot=verify_hot(directory/'hot/manifest.json'), outline=verify_outline(directory/'outlined/manifest.json'))


def main():
    rom_hash = h(source_rom()); reports = {}; bindings = {}; checks = {}
    names = ('rom-lookups', 'mainloop-hot', 'mainloop-lookup', 'mainloop-short',
        'nmi-banked-hot', 'nmi-banked-lookup', 'nmi-banked-short', 'lookup-table-calls',
        'mux-game-lookups', 'mux-game-short')
    for name in names:
        path = ROOT/'data/tests'/name/'report.json'; r = json.loads(path.read_text())
        assert r['passed'], name
        if 'rom_sha256' in r: assert r['rom_sha256'] == rom_hash, name
        for source, digest in r.get('sources', {}).items(): assert h(ROOT/source) == digest, (name, source)
        if 'fixture_elf_sha256' in r: assert h(path.parent/(name+'.elf')) == r['fixture_elf_sha256']
        reports[name] = r; bindings[str(path.relative_to(ROOT))] = h(path)
    for name in ('mainloop-lookup', 'mainloop-short'):
        a, b = reports['mainloop-hot'], reports[name]
        assert a['cases'] == b['cases'] == 1075 and a['vectors_sha256'] == b['vectors_sha256']
        assert a['results'] == b['results']
    for name in ('nmi-banked-lookup', 'nmi-banked-short'):
        a, b = reports['nmi-banked-hot'], reports[name]
        for key in ('calls', 'native_calls', 'device_events', 'state_and_output_sha256',
                'bus_timestamp_feed_sha256', 'primary_command_stream_sha256'):
            assert a[key] == b[key], (name, key)
        assert b['calls'] == 3914 and b['device_apis']['cases'] == 380
        assert b['interrupt_sreg_values_tested'] == list(range(256))
    assert reports['lookup-table-calls']['cases'] == 2848
    assert reports['rom-lookups']['register_seed_calls'] == 3072
    assert reports['rom-lookups']['prg_bytes_checked'] == 32768
    assert reports['rom-lookups']['sreg_values'] == list(range(256))
    assert reports['rom-lookups']['runtime_flash_unchanged'] and reports['rom-lookups']['cached_payload_unchanged']
    assert reports['rom-lookups']['elf_sha256'] == h(ROOT/'data/tests/rom-lookups/rom-lookups.elf')
    for name in ('mainloop-lookup', 'nmi-banked-lookup', 'mainloop-short', 'nmi-banked-short', 'lookup-table-calls'):
        directory = ROOT/'data/tests'/name; metadata = directory/'build.json'; r = json.loads(metadata.read_text())
        short = name.endswith('-short') or name == 'lookup-table-calls'
        assert r['elf_sha256'] == h(directory/(name+'.elf'))
        for path, digest in r['selected_objects'].items(): assert h(path) == digest, path
        base = directory/'base-build.json' if short else metadata
        if short:
            assert r['tool_sha256'] == h(ROOT/'tools/build_short.py') and r['base_build_sha256'] == h(base)
            assert r['branch_manifest_sha256'] == h(directory/'branches/manifest.json')
        checks[name] = check_base(directory, base)
        if short: checks[name]['branches'] = verify_branches(directory/'branches/manifest.json')
        for path in directory.rglob('verification.json'): bindings[str(path.relative_to(ROOT))] = h(path)
    directory = ROOT/'data/tests/mux-game-lookups'; r = reports['mux-game-lookups']
    assert r['tool_sha256'] == h(ROOT/'tools/audit_mux_lookup_budget.py')
    assert r['elf_sha256'] == h(directory/'lookups.elf')
    baseline = ROOT/'data/tests/mux-game-budget/report.json'
    assert r['baseline_report_sha256'] == h(baseline)
    base = json.loads(baseline.read_text())
    for record in base['objects']: assert h(record['source']) == record['source_sha256']
    for record in r['compiled']:
        assert h(record['source']) == record['source_sha256'] and h(record['object']) == record['object_sha256']
        if 'preprocess' in record:
            for path, digest in record['preprocess']['dependencies'].items(): assert h(path) == digest
    for path, digest in r['objects'].items(): assert h(path) == digest
    for path, digest in r['protected_objects'].items(): assert h(path) == digest
    check_lookup(directory/'lookups/manifest.json')
    checks['mux-game-lookups'] = dict(hot=verify_hot(directory/'hot/manifest.json'), outline=verify_outline(directory/'outlined/manifest.json'))
    directory = ROOT/'data/tests/mux-game-short'; s = reports['mux-game-short']
    assert s['tool_sha256'] == h(ROOT/'tools/audit_mux_short_budget.py')
    assert s['parent_report_sha256'] == h(ROOT/'data/tests/mux-game-lookups/report.json')
    assert s['elf_sha256'] == h(directory/'short.elf')
    for path, digest in s['objects'].items(): assert h(path) == digest
    assert s['roots'] == r['roots'] and s['protected_objects'] == r['protected_objects']
    checks['mux-game-short'] = dict(branches=verify_branches(directory/'branches/manifest.json'))
    for name in ('mux-game-lookups', 'mux-game-short'):
        for path in (ROOT/'data/tests'/name).rglob('verification.json'): bindings[str(path.relative_to(ROOT))] = h(path)
    normal = ROOT/'default/SpyVsSpy.uze'
    assert h(normal) == 'dd4350fff70959c0a9924713803a67957da06f963c0859904f951c78f6687d3a'
    report = dict(passed=True, scope=__doc__, tool_sha256=h(__file__), rom_sha256=rom_hash,
        reports=bindings, checks=checks, duplicate_data_bytes=898,
        lookup_program_bytes=r['program_bytes'], short_program_bytes=s['program_bytes'], program_limit=61440,
        partial_program_fits=s['program_fits'], full_game_fit_qualified=False,
        mainloop_cases_per_build=1075, nmi_cases_per_build=3914, table_context_cases=2848,
        lookup_abi_cases=3072, original_prg_bytes_checked=32768,
        normal_package_sha256=h(normal), normal_package_changed=False,
        source_clock_integrated=False, live_gameplay_integrated=False, hardware_irq_qualified=False,
        rollback_implemented=False)
    write_if_changed(ROOT/'data/tests/lookup-integration-summary.json', json.dumps(report, indent=2)+'\n')
    print('PASS: cached original PRG, native branch proofs and original game/NMI effects; partial resident link only', flush=True)


if __name__ == '__main__': main()
