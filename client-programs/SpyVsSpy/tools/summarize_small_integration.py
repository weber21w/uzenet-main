#!/usr/bin/env python3
"""Bind short-sequence AVR sharing to original execution and native images.

The size link remains partial; clock, live presentation, whole-program stack,
hardware, local gameplay integration and Uzenet rollback remain unfinished.
"""
from hashlib import sha256
import json
from pathlib import Path
import statistics
from audit_native_helper_stack import audit as helper_stack
from merge_nmi_small_parts import main as merge_nmi
from merge_small_execution_parts import mainloop as merge_mainloop,renderer as merge_renderer
from native_short_branches import verify as branches
from summarize_lookup_integration import check_base
from verify_native_outline_late import verify as late
from verify_native_outline_small import verify as small
from rom import ROOT,source_rom,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main():
    parent_path=ROOT/'data/tests/late-integration-summary.json';parent=json.loads(parent_path.read_text())
    assert parent['passed'] and parent['rom_sha256']==h(source_rom())
    for p,digest in parent['reports'].items():assert h(ROOT/p)==digest,p
    merge_nmi();merge_mainloop();merge_renderer()
    nmi_dir=ROOT/'data/tests/nmi-banked-small';frozen=nmi_dir/'frozen'
    snapshot=json.loads((frozen/'manifest.json').read_text())
    assert snapshot['tool_sha256']==h(ROOT/'tools/frozen_nmi_small.py')
    for p,digest in snapshot['inputs'].items():assert h(p)==digest,p
    for p,digest in snapshot['images'].items():assert h(frozen/p)==digest,p
    for name in ('mainloop-small','mux-warm-small'):
        f=ROOT/'data/tests'/name/'frozen';snap=json.loads((f/'manifest.json').read_text())
        assert snap['tool_sha256']==h(ROOT/'tools/frozen_small_fixture.py')
        for p,digest in snap['inputs'].items():assert h(p)==digest,p
        for p,digest in snap['images'].items():assert h(f/p)==digest,p
    reports={};bindings={};checks={}
    for name in ('mainloop-late','mainloop-small','nmi-banked-late','nmi-banked-small','mux-warm-late','mux-warm-small'):
        p=ROOT/'data/tests'/name/'report.json';r=json.loads(p.read_text())
        assert r['passed'] and r['rom_sha256']==h(source_rom()),name
        for source,digest in r['sources'].items():assert h(ROOT/source)==digest,(name,source)
        for source,digest in r.get('bindings',{}).items():assert h(ROOT/source)==digest,(name,source)
        assert r['fixture_elf_sha256']==h(p.parent/(name+'.elf'))
        reports[name]=r;bindings[str(p.relative_to(ROOT))]=h(p)
    a,b=reports['mainloop-late'],reports['mainloop-small']
    assert a['cases']==b['cases']==1075 and a['vectors_sha256']==b['vectors_sha256'] and a['results']==b['results']
    a,b=reports['nmi-banked-late'],reports['nmi-banked-small']
    for k in ('calls','native_calls','device_events','state_and_output_sha256','bus_timestamp_feed_sha256','primary_command_stream_sha256'):
        assert a[k]==b[k],k
    assert b['calls']==3914 and b['native_calls']==7828 and b['device_apis']['cases']==380
    assert b['device_apis']['snapshot_replays']==379 and b['device_events']==43617
    nmi_cycles=dict(min=b['native_body_cycles_min'],max=b['native_body_cycles_max'])
    assert b['interrupt_sreg_values_tested']==list(range(256))
    assert snapshot['images']['nmi-banked-small.elf']==b['fixture_elf_sha256']
    a,b=reports['mux-warm-late'],reports['mux-warm-small']
    assert len(a['results'])==len(b['results'])==192
    deltas=[]
    for x,y in zip(a['results'],b['results']):
        for k in ('name','step','plan_sha256','mode','rows'):assert x[k]==y[k],(k,x['name'])
        assert h(ROOT/y['plan_file'])==y['plan_sha256'];deltas.append(y['cycles']-x['cycles'])
    for name in ('mainloop-small','nmi-banked-small','mux-warm-small'):
        d=ROOT/'data/tests'/name;r=json.loads((d/'build.json').read_text())
        assert r['tool_sha256']==h(ROOT/'tools/build_small.py') and r['late_build_sha256']==h(d/'late-build.json')
        assert r['small_manifest_sha256']==h(d/'small/manifest.json') and r['elf_sha256']==h(d/(name+'.elf'))
        previous=json.loads((d/'late-build.json').read_text())
        assert previous['tool_sha256']==h(ROOT/'tools/build_late.py')
        assert previous['short_build_sha256']==h(d/'short-build.json')
        short=json.loads((d/'short-build.json').read_text())
        assert short['tool_sha256']==h(ROOT/'tools/build_short.py') and short['base_build_sha256']==h(d/'base-build.json')
        for record in (r,previous,short):
            for p,digest in record['selected_objects'].items():assert h(p)==digest,p
        inputs={x['output'] for x in json.loads((d/'late/manifest.json').read_text())['objects']}
        m=json.loads((d/'small/manifest.json').read_text());assert inputs=={x['source'] for x in m['objects']}
        replacements={x['source']:x['output'] for x in m['objects']}
        assert list(r['selected_objects'])==[replacements.get(p,p) for p in previous['selected_objects']]
        assert r['link_command']==[replacements.get(p,p) for p in previous['link_command']]
        checks[name]=check_base(d,d/'base-build.json')
        checks[name].update(branches=branches(d/'branches/manifest.json'),late=late(d/'late/manifest.json'),small=small(d/'small/manifest.json'))
        for p in d.rglob('verification.json'):bindings[str(p.relative_to(ROOT))]=h(p)
    d=ROOT/'data/tests/mux-game-small';p=d/'report.json';budget=json.loads(p.read_text())
    prior_path=ROOT/'data/tests/mux-game-late/report.json';prior=json.loads(prior_path.read_text())
    assert budget['passed'] and budget['tool_sha256']==h(ROOT/'tools/audit_mux_small_budget.py')
    assert budget['parent_report_sha256']==h(prior_path) and budget['elf_sha256']==h(d/'small.elf')
    assert budget['roots']==prior['roots'] and budget['protected_objects']==prior['protected_objects']
    for p,digest in budget['objects'].items():assert h(p)==digest,p
    for p,digest in budget['protected_objects'].items():assert h(p)==digest,p
    checks['mux-game-small']=dict(small=small(d/'small/manifest.json'),helper_stack=helper_stack(d/'small.elf',d/'helper-stack.json'))
    for p in (d/'report.json',d/'small/verification.json',d/'helper-stack.json'):bindings[str(p.relative_to(ROOT))]=h(p)
    assert h(ROOT/'default/SpyVsSpy.uze')=='dd4350fff70959c0a9924713803a67957da06f963c0859904f951c78f6687d3a'
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=h(source_rom()),parent_summary_sha256=h(parent_path),
        reports=bindings,checks=checks,mainloop_cases=1075,nmi_cases=3914,native_nmi_calls=7828,renderer_plans=192,
        program_bytes=budget['program_bytes'],program_limit=61440,bytes_saved=budget['bytes_saved'],application_margin=61440-budget['program_bytes'],
        renderer_cli_cycle_delta_vs_late=dict(min=min(deltas),median=statistics.median(deltas),max=max(deltas)),
        nmi_cli_body_cycles=nmi_cycles,device_api_cases=380,device_api_snapshot_replays=379,
        full_game_fit_qualified=False,complete_stack_bound_qualified=False,source_clock_integrated=False,
        live_gameplay_integrated=False,hardware_irq_qualified=False,rollback_implemented=False,normal_package_changed=False)
    write_if_changed(ROOT/'data/tests/small-integration-summary.json',json.dumps(report,indent=2)+'\n')
    print('PASS: short native sequences, original game/NMI effects and exact renderer plans; partial resident link only',flush=True)


if __name__=='__main__':main()
