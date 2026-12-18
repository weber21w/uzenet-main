#!/usr/bin/env python3
"""Bind seeded native NTSC phase and autonomous work/NMI integration proofs.

The reference compiles pinned unchanged Mesen phase methods with inert
non-phase callbacks. Power-on synchronization, complete PPU behavior, nested
source NMIs, whole-game work and physical raster coexistence remain unqualified.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from prepare_source_phase import FILES, PIN, method
from rom import ROOT, Rom, source_rom, write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from check_phase_work import cases
    rom=Rom.read(source_rom());bindings={}
    def bind(p):
        p=Path(p);p=p if p.is_absolute() else ROOT/p
        try:key=str(p.relative_to(ROOT))
        except ValueError:key=str(p)
        bindings[key]=h(p);return p
    def load(p):return json.loads(bind(p).read_text())
    def hashes(rows):
        for p,digest in rows.items():assert h(bind(p))==digest,p
    old=load('data/tests/source-nmi-summary.json')
    assert old['passed'] and old['rom_sha256']==rom.digest
    assert old['tool_sha256']==h(ROOT/'tools/summarize_source_nmi.py')
    hashes(old['bindings'])
    fixture=load('data/tests/source-nmi/fixture.json');hashes(fixture['inputs'])
    for p,digest in fixture['images'].items():assert h(bind(ROOT/'data/tests/source-nmi'/p))==digest,p
    meta=load('data/reference-source-phase/methods.json');d=ROOT/'data/reference-source-phase'
    assert meta['mesen_commit']==PIN and meta['tool_sha256']==h(bind('tools/prepare_source_phase.py'))
    assert meta['sources']==FILES
    for p,digest in FILES.items():assert h(bind(d/'sources'/p))==digest,p
    chunks=[]
    for signature,row in meta['methods'].items():
        raw=method((d/'sources'/row['source']).read_text(),signature)
        assert sha256(raw.encode()).hexdigest()==row['sha256'],signature
        chunks.append(raw)
    assert len(chunks)==14
    assert (d/'methods.inc').read_text()=='\n\n'.join(chunks)+'\n'
    assert meta['generated_sha256']==h(bind(d/'methods.inc'))
    assert h(bind(d/'sources/Mesen-LICENSE'))=='8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903'
    unit_path='data/tests/source-phase/report.json';unit=load(unit_path)
    assert unit['passed'] and unit['cases']==16027 and unit['snapshot_replays']==32
    assert unit['context_bytes']==27 and unit['ppu_alignment_cases']==[0,1,2,3]
    assert unit['abi_checked']==['spy_source_phase_accept','spy_source_phase_advance']
    assert unit['tool_sha256']==h(ROOT/'tools/check_source_phase.py');hashes(unit['sources'])
    assert unit['fixture_elf_sha256']==h(bind('data/tests/source-phase/source-phase.elf'))
    assert unit['reference_sha256']==h(bind(d/'reference'))
    assert unit['emulator_sha256']==h(bind(Path(args.emulator).resolve()))
    work=[]
    for name,count,replays in (('phase-work',101,6),('phase-expiry',1,0)):
        r=load(f'data/tests/{name}/report.json');work.append(r)
        assert r['passed'] and r['cases']==len(r['results'])==count and r['snapshot_replays']==replays
        assert r['tool_sha256']==h(ROOT/'tools/check_phase_work.py') and r['rom_sha256']==rom.digest
        hashes(r['sources'])
        assert r['fixture_elf_sha256']==h(bind(f'data/tests/{name}/{name}.elf'))
        assert r['phase_report_sha256']==h(ROOT/unit_path)
        assert r['reference_sha256']==unit['reference_sha256'] and r['emulator_sha256']==unit['emulator_sha256']
        assert r['native_nmi_fixture_sha256']==h(ROOT/'data/tests/source-nmi/fixture.json')
        for k in ('input_deadlines','input_bus_timing','input_nmi_duration','power_on_sync_qualified',
                  'nested_source_nmi_qualified','whole_game_work_covered','live_gameplay_integrated','physical_irq_qualified'):
            assert r[k] is False,(name,k)
    normal,expiry=work
    keys=('entry','alignment','initial_scanline','initial_dot','countdown','request')
    assert [tuple(r[k] for k in keys) for r in normal['results']]==list(cases())
    assert normal['abi_checked']==['spy_ending_wait_ea82','spy_timed_oam_copy_909a','spy_timed_oam_publish_9085']
    for row in normal['results']:
        if row['entry']==0xea82:assert row['nmi_events']==row['countdown']
        else:assert row['nmi_events'] in (0,1)
    assert expiry['abi_checked']==['spy_expiry_delay_f11d']
    delay=expiry['results'][0]
    assert tuple(delay[k] for k in keys)==(0xf11d,3,240,338,0,0)
    assert (delay['nmi_events'],delay['source_cycles'],delay['work_instructions'],delay['handler_instructions'])==(174,5163011,1374488,11832)
    assert delay['source_cycles']-5033815==129196
    normal_sha=h(bind('default/SpyVsSpy.uze'));assert normal_sha==old['normal_uze_sha256']=='dd4350fff70959c0a9924713803a67957da06f963c0859904f951c78f6687d3a'
    bind('default/Makefile.source-phase');bind(__file__);bind(source_rom())
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,bindings=bindings,
        primary_mesen_commit=PIN,unchanged_primary_methods=len(chunks),phase_context_bytes=27,
        phase_cases=unit['cases'],continuous_work_cases=normal['cases'],full_expiry_delay_cases=expiry['cases'],
        phase_derived_nmi_events=sum(row['nmi_events'] for r in work for row in r['results']),
        snapshots_replayed=unit['snapshot_replays']+sum(r['snapshot_replays'] for r in work),
        expiry_delay=delay,seeded_ntsc_phase_qualified=True,input_deadlines=False,input_bus_timing=False,input_nmi_duration=False,
        source_power_on_sync_qualified=False,full_ppu_qualified=False,nested_source_nmi_qualified=False,
        whole_game_work_covered=False,live_gameplay_integrated=False,physical_irq_qualified=False,
        complete_stack_bound_qualified=False,normal_uze_sha256=normal_sha,normal_package_changed=False)
    write_if_changed(ROOT/'data/tests/source-phase-summary.json',json.dumps(report,indent=2)+'\n')
    print(f"PASS: {unit['cases']} phase comparisons, {normal['cases']} continuous-work cases, full F11D delay through {delay['nmi_events']} derived NMIs",flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');main(p.parse_args())
