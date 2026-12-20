#!/usr/bin/env python3
"""Bind fixed-ZP native access specialization and original-ROM comparisons.

The configured source ZP is a build ABI, not an arbitrary pointer parameter.
These are CLI execution checks and a partial integration size link. Real
source timing, full-game fit, IRQ/stack bounds and networking remain open.
"""
from hashlib import sha256
import json
from pathlib import Path
from verify_native_hot import verify as verify_hot
from verify_native_outline_extended import verify as verify_outline
from rom import ROOT,source_rom,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    reports={};bindings={};checks={}
    for name in ('mainloop-outlined','mainloop-hot','nmi-banked-outlined','nmi-banked-hot',
                 'mux-warm-outlined','mux-warm-hot','mux-game-hot'):
        path=ROOT/'data/tests'/name/'report.json';r=json.loads(path.read_text())
        assert r['passed'] and r['rom_sha256']==h(source_rom()),name
        for source,digest in r.get('sources',{}).items():assert h(ROOT/source)==digest,(name,source)
        if 'fixture_elf_sha256' in r:assert h(path.parent/(name+'.elf'))==r['fixture_elf_sha256']
        reports[name]=r;bindings[str(path.relative_to(ROOT))]=h(path)
    a,b=reports['mainloop-outlined'],reports['mainloop-hot']
    assert a['cases']==b['cases']==1075 and a['vectors_sha256']==b['vectors_sha256']
    assert a['results']==b['results']
    a,b=reports['nmi-banked-outlined'],reports['nmi-banked-hot']
    for key in ('calls','native_calls','device_events','state_and_output_sha256',
                'bus_timestamp_feed_sha256','primary_command_stream_sha256'):
        assert a[key]==b[key],key
    assert b['calls']==3914 and b['device_apis']['cases']==380
    assert b['interrupt_sreg_values_tested']==list(range(256))
    a,b=reports['mux-warm-outlined'],reports['mux-warm-hot']
    assert len(a['results'])==len(b['results'])==192
    for x,y in zip(a['results'],b['results']):
        for key in ('name','step','plan_sha256','mode','rows'):assert x[key]==y[key],key
    for name in ('mainloop-hot','nmi-banked-hot','mux-warm-hot'):
        directory=ROOT/'data/tests'/name;record=json.loads((directory/'build.json').read_text())
        for key,tool in (('tool_sha256','build_hot.py'),('hot_tool_sha256','native_hot_state.py'),
                         ('edits_tool_sha256','native_edits.py'),('selection_sha256','hot_source_selection.py'),
                         ('outliner_extension_sha256','native_outline_extended.py')):
            assert record[key]==h(ROOT/'tools'/tool),key
        assert record['elf_sha256']==h(directory/(name+'.elf'))
        for path,digest in record['selected_objects'].items():assert h(path)==digest,path
        assert record['base_build_sha256']==h(directory/'base-build.json')
        base=json.loads((directory/'base-build.json').read_text())
        for path,digest in base['inputs'].items():assert h(ROOT/path)==digest,path
        checks[name]={'hot':verify_hot(directory/'hot/manifest.json'),
                      'outline':verify_outline(directory/'hot-outlined/manifest.json')}
        for path in (directory/'hot/verification.json',directory/'hot-outlined/verification.json'):
            bindings[str(path.relative_to(ROOT))]=h(path)
    directory=ROOT/'data/tests/mux-game-hot';budget=reports['mux-game-hot']
    for path,digest in budget['objects'].items():assert h(path)==digest,path
    assert budget['elf_sha256']==h(directory/'hot.elf')
    assert budget['tool_sha256']==h(ROOT/'tools/audit_mux_hot_budget.py')
    assert h(ROOT/'data/tests/mux-game-budget/report.json')==budget['baseline_report_sha256']
    for path,digest in budget['protected_objects'].items():assert h(path)==digest,path
    checks['mux-game-hot']={'hot':verify_hot(directory/'hot/manifest.json'),
                           'outline':verify_outline(directory/'outlined/manifest.json')}
    for path in (directory/'hot/verification.json',directory/'outlined/verification.json'):
        bindings[str(path.relative_to(ROOT))]=h(path)
    report=dict(passed=True,scope=__doc__,rom_sha256=h(source_rom()),reports=bindings,checks=checks,
        mainloop_cases=1075,nmi_cases=3914,native_nmi_calls=7828,device_api_cases=380,
        renderer_plans=192,program_bytes=budget['program_bytes'],program_limit=61440,
        bytes_over_limit=budget['bytes_over_limit'],normal_package_changed=False,
        source_clock_integrated=False,full_game_fit_qualified=False,hardware_irq_qualified=False,
        live_gameplay_integrated=False,rollback_implemented=False,tool_sha256=h(Path(__file__)))
    write_if_changed(ROOT/'data/tests/hot-integration-summary.json',json.dumps(report,indent=2)+'\n')
    print('PASS: fixed source RAM accesses, original game/NMI results and exact cache plans; production integration remains open')


if __name__=='__main__':main()
