#!/usr/bin/env python3
"""Bind the native outlined build, original-ROM oracles and partial size link.

The executable fixtures use explicit test scheduling and data services. They
do not establish full game fit, production source timing, audible output,
hardware IRQ/stack bounds, live gameplay or Uzenet rollback.
"""
from hashlib import sha256
import json
from pathlib import Path
from verify_native_outline import verify
from rom import ROOT, source_rom, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def main():
    reports = {}; bindings = {}
    names = ('mainloop-factored','mainloop-outlined','nmi-banked-compact','nmi-banked-outlined',
             'mux-warm-retained','mux-warm-outlined','mux-game-outlined')
    for name in names:
        path = ROOT/'data/tests'/name/'report.json'; report = json.loads(path.read_text())
        assert report['passed'] and report['rom_sha256'] == h(source_rom()), name
        for source, digest in report.get('sources',{}).items(): assert h(ROOT/source) == digest, (name,source)
        if 'fixture_elf_sha256' in report:
            assert h(path.parent/(name+'.elf')) == report['fixture_elf_sha256'], name
        reports[name] = report; bindings[str(path.relative_to(ROOT))] = h(path)
    a,b = reports['mainloop-factored'],reports['mainloop-outlined']
    assert a['cases'] == b['cases'] == 1075
    assert a['vectors_sha256'] == b['vectors_sha256'] and a['results'] == b['results']
    a,b = reports['nmi-banked-compact'],reports['nmi-banked-outlined']
    for key in ('calls','native_calls','device_events','state_and_output_sha256',
                'bus_timestamp_feed_sha256','primary_command_stream_sha256'):
        assert a[key] == b[key], ('NMI changed',key)
    assert b['calls'] == 3914 and b['device_apis']['cases'] == 380
    assert b['interrupt_sreg_values_tested'] == list(range(256))
    a,b = reports['mux-warm-retained'],reports['mux-warm-outlined']
    assert len(a['results']) == len(b['results']) == 192
    for before,after in zip(a['results'],b['results']):
        for key in ('name','step','plan_sha256','mode','rows'): assert before[key] == after[key], key
    checked = {}
    for name in ('mainloop-outlined','nmi-banked-outlined','mux-warm-outlined'):
        directory = ROOT/'data/tests'/name
        record = json.loads((directory/'build.json').read_text())
        assert record['tool_sha256'] == h(ROOT/'tools/build_outlined.py')
        assert record['outliner_sha256'] == h(ROOT/'tools/native_outline.py')
        assert record['elf_sha256'] == h(directory/(name+'.elf'))
        for obj in record['original_objects']:
            assert h(obj['source']) == obj['source_sha256'] and h(obj['object']) == obj['object_sha256']
            for generation in obj['preprocess']:
                for path,digest in generation['dependencies'].items(): assert h(path) == digest, path
        for path,digest in (*record['selected_objects'].items(),*record['inputs'].items()): assert h(ROOT/path) == digest, path
        checked[name] = verify(directory/'outlined/manifest.json')
        bindings[str((directory/'outlined/verification.json').relative_to(ROOT))] = h(directory/'outlined/verification.json')
    budget = reports['mux-game-outlined']; directory = ROOT/'data/tests/mux-game-outlined'
    assert budget['outliner_sha256'] == h(ROOT/'tools/native_outline.py')
    assert budget['tool_sha256'] == h(ROOT/'tools/audit_mux_outline_budget.py')
    for path,digest in budget['objects'].items(): assert h(path) == digest, path
    assert h(directory/'outlined.elf') == budget['elf_sha256']
    assert h(ROOT/'data/tests/mux-game-budget/report.json') == budget['baseline_report_sha256']
    checked['mux-game-outlined'] = verify(directory/'obj/manifest.json')
    bindings[str((directory/'obj/verification.json').relative_to(ROOT))] = h(directory/'obj/verification.json')
    write_if_changed(ROOT/'data/tests/outlined-integration-summary.json', json.dumps(dict(
        passed=True, scope=__doc__,rom_sha256=h(source_rom()),reports=bindings,
        mainloop_cases=1075,nmi_cases=3914,native_nmi_calls=7828,device_api_cases=380,
        byte_identical_renderer_plans=192,static_expansion_checks=checked,
        resident_program_bytes=budget['program_bytes'],program_limit=61440,
        bytes_over_limit=budget['bytes_over_limit'],saved_program_bytes=budget['saved_program_bytes'],
        added_stack_bytes_per_active_helper=2,full_game_fit_qualified=False,
        source_clock_integrated=False,live_gameplay_integrated=False,rollback_implemented=False,
        normal_package_changed=False,tool_sha256=h(Path(__file__))),indent=2)+'\n')
    print('PASS: native outlining expands exactly and matches original game/NMI/renderer oracles; production integration remains open')


if __name__ == '__main__': main()
