#!/usr/bin/env python3
"""Bind resident AI/world timing proofs and the separate live prototype.

Tests qualify observed paths from declared initial states; they do not certify
all graph paths, power-on alignment, real-time cadence, waveform audio or
rollback. Static original-address coverage gaps remain explicit.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from generate_timed_bulk import ENTRIES,TABLES,targets,graph
from rom import ROOT,Rom,source_rom,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    bindings={}
    def bind(p):
        p=Path(p);p=p if p.is_absolute() else ROOT/p
        try:key=str(p.relative_to(ROOT))
        except ValueError:key=str(p)
        bindings[key]=h(p);return p
    def load(p):return json.loads(bind(p).read_text())
    def hashes(rows):
        for p,digest in rows.items():assert h(bind(p))==digest,p
    def package(elf,uze):
        with tempfile.TemporaryDirectory(prefix='spy-world-',dir='/tmp') as tmp:
            binary=Path(tmp)/'program.bin'
            subprocess.run([args.avr_prefix+'objcopy','-O','binary','-R','.eeprom',str(bind(elf)),str(binary)],check=True)
            program=binary.read_bytes()
        raw=bind(uze).read_bytes();payload=bind('data/SpyVsSpy.dat').read_bytes()
        assert raw[:8]==b'UZEBOX\1\0' and struct.unpack_from('<I',raw,8)[0]==len(program)<=61440
        assert raw[512:512+len(program)]==program and struct.unpack_from('<I',raw,334)[0]==zlib.crc32(program)
        assert raw[512+len(program):0xf200]==b'\xff'*(61440-len(program))
        assert raw[0xf200:]==payload and struct.unpack_from('<I',raw,405)[0]==len(payload)
        return dict(program_bytes=len(program),package_bytes=len(raw),payload_bytes=len(payload),uze_sha256=h(uze),elf_sha256=h(elf))
    phase=load('data/tests/source-phase-span/report.json');assert phase['passed'] and phase['cases']==17105;hashes(phase['sources'])
    retained=load('data/tests/stream-retained/report.json');assert retained['passed'];hashes(retained['sources']);hashes(retained['bindings'])
    rom=Rom.read(source_rom());meta=load('data/native/timed-bulk/manifest.json');nodes=graph(rom)
    for field,p in (('generator_sha256','tools/generate_timed_bulk.py'),('emitter_sha256','tools/dense_bulk_codegen.py'),
            ('decoder_sha256','tools/disassemble.py'),('timing_table_sha256',sys.modules[MPU.__module__].__file__),
            ('output_sha256','data/native/timed-bulk/world.S')):assert meta[field]==h(bind(p)),field
    assert meta['rom_sha256']==rom.digest and len(meta['source_instructions'])==len(nodes)
    assert meta['entries']=={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()}
    assert meta['resolved_dispatch_tables']=={str(pc):targets(rom,pc) for pc in TABLES}
    fmt=load('data/native/timed-bulk/verification.json')
    assert fmt['passed'] and fmt['tool_sha256']==h(bind('tools/verify_timed_bulk.py'))
    assert fmt['assembly_sha256']==meta['output_sha256'] and fmt['manifest_sha256']==h(ROOT/'data/native/timed-bulk/manifest.json')
    assert fmt['source_sites']==len(nodes) and not fmt['source_opcode_fetch'] and not fmt['source_pc_dispatch']
    parent=load('data/tests/timed-world-summary.json');assert parent['passed'] and parent['rom_sha256']==rom.digest
    # The new phase suite recompiles this host executable. Keep its historical
    # hash explicit; revalidate every other parent binding and qualify the new
    # executable through fresh primary comparisons and all new runtime suites.
    reference_key='data/reference-source-phase/reference'
    parent_reference=parent['bindings'][reference_key]
    hashes({p:v for p,v in parent['bindings'].items() if p!=reference_key})
    assert phase['reference_sha256']==h(bind(reference_key))
    for p,v in phase['sources'].items():
        if p in parent['bindings']:assert v==parent['bindings'][p],('changed primary source',p)
    profile=load('data/tests/live-fast-profile/report.json')
    assert profile['tool_sha256']==h(bind('tools/profile_live_work.py')) and profile['emulator_sha256']==h(args.emulator)
    d=ROOT/'data/tests/timed-bulk';fixture=load(d/'fixture.json');hashes(fixture['signature']['inputs'])
    assert fixture['signature']['compiler_sha256']==h(bind(shutil.which(args.avr_prefix+'gcc')))
    for name,digest in fixture['images'].items():assert h(bind(d/name))==digest,name
    reports={};pcs=set();branches=set();dispatches=set();abi=set();results=[];replays=0;edges=0
    for suite,count in (('services',816),('players',3623),('actions',2264),('ai',239),('world',48),('aliases',10)):
        r=load(d/(suite+'.json'));assert r['passed'] and r['suite']==suite and r['cases']==len(r['results'])==count
        assert r['tool_sha256']==h(bind('tools/check_timed_bulk.py')) and r['rom_sha256']==rom.digest
        assert r['fixture_manifest_sha256']==h(d/'fixture.json') and r['fixture_elf_sha256']==h(d/'timed-bulk.elf')
        assert r['emulator_sha256']==h(bind(Path(args.emulator).resolve()))
        assert r['reference_sha256']==h(bind('data/reference-source-phase/reference'))
        assert r['native_nmi_fixture_sha256']==h(bind('data/tests/source-nmi/fixture.json'))
        assert r['phase_report_sha256']==h(bind('data/tests/source-phase/report.json'))
        hashes(r['sources'])
        inputs=dict(r['sources'])
        if suite=='aliases':
            p=bind('tools/check_timed_bulk_aliases.py');assert r['vector_factory_sha256']==h(p);inputs.pop(str(p.resolve()))
        assert inputs==fixture['signature']['inputs']
        assert not any(r[k] for k in ('input_deadlines','input_bus_timing','input_nmi_duration','shortened_source_waits','power_on_sync_qualified',
            'nested_source_nmi_qualified','whole_game_work_covered','live_gameplay_integrated','physical_irq_qualified'))
        assert r['foreground_instructions']==sum(v['work_instructions'] for v in r['results'])
        assert r['phase_derived_nmi_events']==sum(v['nmi_events'] for v in r['results'])
        reports[suite]=dict(cases=count,foreground_instructions=r['foreground_instructions'],nmi_events=r['phase_derived_nmi_events'])
        pcs.update(r['source_pcs']);branches.update(map(tuple,r['branch_outcomes']));dispatches.update(map(tuple,r['dispatch_targets']));abi.update(r['abi_checked'])
        results+=r['results'];replays+=r['snapshot_replays'];edges+=len(r['edge_cases'])
    fixture_package=package(d/'timed-bulk.elf',d/'timed-bulk.uze')
    live=load('data/tests/live-fast/report.json');assert live['passed'];hashes(live['sources'])
    assert live['emulator_sha256']==h(args.emulator) and live['rom_sha256']==rom.digest
    live_package=package(ROOT/'default/SpyLiveFast.elf',ROOT/'default/SpyLiveFast.uze')
    assert profile['elf_sha256']==live_package['elf_sha256']
    assert live['uze_sha256']==live_package['uze_sha256'] and live['elf_sha256']==live_package['elf_sha256']
    assert live['published_pixels_verified']==len(live['frames'])*57344 and live['uncropped_beam_pixels_verified']==57344
    vectors=load('data/native/live-fast/vectors.json');assert vectors['passed'] and vectors['nonvector_bytes_unchanged']
    assert vectors['output_elf_sha256']==live_package['elf_sha256'] and vectors['tool_sha256']==h(bind('tools/fix_fast_vectors.py'))
    branch_total={(pc,outcome) for pc,row in nodes.items() if row[1]=='r' for outcome in (False,True)}
    targets_total={(pc,t) for pc in TABLES for t in targets(rom,pc)}
    summary=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,tool_sha256=h(__file__),bindings=bindings,suites=reports,
        cases=len(results),source_instructions=len(nodes),source_bytes=fmt['source_bytes'],native_helper_forms=len(meta['static_native_helpers']),
        public_entries=len(ENTRIES),checked_public_entries=len(abi),fixture=fixture_package,live=live_package,
        foreground_instructions=sum(r['work_instructions'] for r in results),foreground_cpu_cycles=sum(r['foreground_cycles'] for r in results),
        nmi_events=sum(r['nmi_events'] for r in results),bus_records=sum(r['bus_accesses'] for r in results),
        wait_polls=sum(r['wait_poll_instructions'] for r in results),snapshot_replays=replays,error_recovery_checks=edges,
        observed_foreground_pcs=sorted(pcs),unobserved_as_foreground=sorted(set(nodes)-pcs),
        branch_outcomes_observed=len(branches),branch_outcomes_unobserved=sorted(branch_total-branches),
        dispatch_targets_observed=len(dispatches),dispatch_targets_unobserved=sorted(targets_total-dispatches),
        live_continuous_source_comparison=live['continuous_source_comparison'],live_publications=len(live['frames']),
        live_distinct_pictures=live['distinct_pictures'],live_pixels_checked=live['published_pixels_verified'],
        live_beam_pixels_checked=live['uncropped_beam_pixels_verified'],live_stack_guard_bytes=live['stack_guard_untouched'],
        publication_avr_cycles=[r['publication_avr_cycles'] for r in live['frames'] if 'publication_avr_cycles' in r],
        historical_parent_reference_sha256=parent_reference,current_primary_reference_sha256=phase['reference_sha256'],
        parent_reference_executable_rebuilt=(parent_reference!=phase['reference_sha256']),
        native_profile=profile['reports'],source_viewport=live['source_viewport'],guarded_bulk_batches=live['guarded_bulk_batches'],
        phase_comparisons=phase['cases'],retained_pairs=len(retained['results']),retained_rejections=retained['rejections'],retained_pixels=retained['pixels_checked'],
        source_logic_during_visible_scanout=False,no_blanking_qualified=False,real_time_qualified=False,power_on_alignment_qualified=False,nested_source_nmi_qualified=False,
        complete_gameplay=False,audio_output=False,rollback=False)
    write_if_changed(ROOT/'data/tests/timed-bulk-summary.json',json.dumps(summary,indent=2)+'\n')
    print('PASS: optimized source timing and retained rendering;',len(results),'cases;',len(nodes),'compiled source instructions; live beam/source comparisons bound')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');main(p.parse_args())
