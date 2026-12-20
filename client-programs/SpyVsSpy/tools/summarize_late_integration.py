#!/usr/bin/env python3
"""Bind second native outlining to original game/NMI and renderer comparisons.

All new helpers are resident AVR code. These are CLI comparisons and a partial
resident size link. Full-game fit, clock/raster/IRQ/stack qualification, live
gameplay and Uzenet rollback remain unfinished.
"""
from hashlib import sha256
import json
from pathlib import Path
import statistics
from native_short_branches import verify as verify_branches
from audit_native_helper_stack import audit as audit_helper_stack
from merge_nmi_late_parts import main as merge_nmi_parts
from summarize_lookup_integration import check_base
from verify_native_outline_late import verify as verify_late
from rom import ROOT, source_rom, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def main():
    parent_path = ROOT/'data/tests/lookup-integration-summary.json'; parent = json.loads(parent_path.read_text())
    assert parent['passed'] and parent['rom_sha256'] == h(source_rom())
    for path, digest in parent['reports'].items(): assert h(ROOT/path) == digest, path
    nmi_path=ROOT/'data/tests/nmi-banked-late/report.json'
    if nmi_path.exists() and json.loads(nmi_path.read_text()).get('guarded_independent_batches'):
        merge_nmi_parts()
        frozen=nmi_path.parent/'frozen';snapshot=json.loads((frozen/'manifest.json').read_text())
        assert snapshot['tool_sha256']==h(ROOT/'tools/frozen_nmi_build.py')
        for p,digest in snapshot['inputs'].items():assert h(p)==digest,p
        for p,digest in snapshot['images'].items():assert h(frozen/p)==digest,p
        assert snapshot['images']['nmi-banked-late.elf']==json.loads(nmi_path.read_text())['fixture_elf_sha256']
    reports = {}; bindings = {}; checks = {}
    for name in ('mainloop-short', 'mainloop-late', 'nmi-banked-short', 'nmi-banked-late',
            'mux-warm-hot', 'mux-warm-late'):
        path = ROOT/'data/tests'/name/'report.json'; r = json.loads(path.read_text())
        assert r['passed'] and r['rom_sha256'] == h(source_rom()), name
        for source, digest in r['sources'].items(): assert h(ROOT/source) == digest, (name, source)
        for source, digest in r.get('bindings', {}).items(): assert h(ROOT/source) == digest, (name, source)
        assert r['fixture_elf_sha256'] == h(path.parent/(name+'.elf'))
        if 'fixture_uze_sha256' in r: assert r['fixture_uze_sha256'] == h(path.parent/(name+'.uze'))
        reports[name] = r; bindings[str(path.relative_to(ROOT))] = h(path)
    a, b = reports['mainloop-short'], reports['mainloop-late']
    assert a['cases'] == b['cases'] == 1075 and a['vectors_sha256'] == b['vectors_sha256']
    assert a['results'] == b['results']
    a, b = reports['nmi-banked-short'], reports['nmi-banked-late']
    for key in ('calls', 'native_calls', 'device_events', 'state_and_output_sha256',
            'bus_timestamp_feed_sha256', 'primary_command_stream_sha256'):
        assert a[key] == b[key], key
    assert b['calls'] == 3914 and b['native_calls'] == 7828 and b['device_apis']['cases'] == 380
    assert b['interrupt_sreg_values_tested'] == list(range(256))
    a, b = reports['mux-warm-hot'], reports['mux-warm-late']
    assert len(a['results']) == len(b['results']) == 192
    renderer_cycle_deltas = [y['cycles']-x['cycles'] for x, y in zip(a['results'], b['results'])]
    for x, y in zip(a['results'], b['results']):
        for key in ('name', 'step', 'plan_sha256', 'mode', 'rows'): assert x[key] == y[key], (key, x['name'])
        assert h(ROOT/y['plan_file']) == y['plan_sha256']
    for name in ('mainloop-late', 'nmi-banked-late', 'mux-warm-late'):
        directory = ROOT/'data/tests'/name; record = json.loads((directory/'build.json').read_text())
        assert record['tool_sha256'] == h(ROOT/'tools/build_late.py')
        assert record['short_build_sha256'] == h(directory/'short-build.json')
        assert record['late_manifest_sha256'] == h(directory/'late/manifest.json')
        assert record['elf_sha256'] == h(directory/(name+'.elf'))
        for path, digest in record['selected_objects'].items(): assert h(path) == digest
        short = json.loads((directory/'short-build.json').read_text())
        assert short['tool_sha256'] == h(ROOT/'tools/build_short.py')
        assert short['base_build_sha256'] == h(directory/'base-build.json')
        for path, digest in short['selected_objects'].items(): assert h(path) == digest
        branches = json.loads((directory/'branches/manifest.json').read_text())
        selected = {r['output'] for r in branches['objects'] if r['source'] in branches['selected']}
        late = json.loads((directory/'late/manifest.json').read_text())
        assert selected == {r['source'] for r in late['objects']}
        replacements = {r['source']: r['output'] for r in late['objects']}
        linked = [replacements.get(p, p) for p in short['selected_objects']]
        assert linked == list(record['selected_objects'])
        assert record['link_command'] == [replacements.get(p, p) for p in short['link_command']]
        checks[name] = check_base(directory, directory/'base-build.json')
        checks[name]['branches'] = verify_branches(directory/'branches/manifest.json')
        checks[name]['late'] = verify_late(directory/'late/manifest.json')
        for path in directory.rglob('verification.json'): bindings[str(path.relative_to(ROOT))] = h(path)
    directory = ROOT/'data/tests/mux-game-late'; path = directory/'report.json'
    budget = json.loads(path.read_text()); prior_path = ROOT/'data/tests/mux-game-short/report.json'
    prior = json.loads(prior_path.read_text())
    assert budget['passed'] and budget['tool_sha256'] == h(ROOT/'tools/audit_mux_late_budget.py')
    assert budget['parent_report_sha256'] == h(prior_path)
    assert budget['elf_sha256'] == h(directory/'late.elf')
    assert budget['roots'] == prior['roots'] and budget['protected_objects'] == prior['protected_objects']
    assert budget['prior_program_bytes'] == prior['program_bytes']
    for path, digest in budget['objects'].items(): assert h(path) == digest
    for path, digest in budget['protected_objects'].items(): assert h(path) == digest
    checks['mux-game-late'] = dict(late=verify_late(directory/'late/manifest.json'))
    checks['mux-game-late']['helper_stack'] = audit_helper_stack(directory/'late.elf', directory/'helper-stack.json')
    for path in (directory/'report.json', directory/'late/verification.json', directory/'helper-stack.json'): bindings[str(path.relative_to(ROOT))] = h(path)
    negative_path = ROOT/'data/tests/mux-game-tail/negative-result.json'
    negative = json.loads(negative_path.read_text())
    for path, digest in negative['archived_tool_sources'].items(): assert h(ROOT/path) == digest
    before = ROOT/'data/tests/mux-game-short/short.bin'; after = ROOT/'data/tests/mux-game-tail/tail.bin'
    assert before.read_bytes() == after.read_bytes()
    assert h(before) == negative['linked_text_sha256']
    bindings[str(negative_path.relative_to(ROOT))] = h(negative_path)
    assert h(ROOT/'default/SpyVsSpy.uze') == parent['normal_package_sha256']
    report = dict(passed=True, scope=__doc__, tool_sha256=h(__file__), rom_sha256=h(source_rom()),
        parent_summary_sha256=h(parent_path), reports=bindings, checks=checks,
        mainloop_cases=1075, nmi_cases=3914, native_nmi_calls=7828, renderer_plans=192,
        program_bytes=budget['program_bytes'], program_limit=61440, bytes_saved=budget['bytes_saved'],
        application_margin=61440-budget['program_bytes'], partial_program_fits=budget['program_fits'],
        added_stack_bytes_per_active_late_helper=2, complete_stack_bound_qualified=False,
        renderer_cli_cycle_delta_vs_hot=dict(min=min(renderer_cycle_deltas),
            median=statistics.median(renderer_cycle_deltas), max=max(renderer_cycle_deltas)),
        full_game_fit_qualified=False, source_clock_integrated=False, live_gameplay_integrated=False,
        hardware_irq_qualified=False, rollback_implemented=False, normal_package_changed=False)
    write_if_changed(ROOT/'data/tests/late-integration-summary.json', json.dumps(report, indent=2)+'\n')
    print('PASS: second native outlining, original game/NMI effects and exact renderer plans; partial resident link only', flush=True)


if __name__ == '__main__': main()
