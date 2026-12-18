#!/usr/bin/env python3
"""Bind one resident timed action/input/graphics image and its comparison suites.

This qualifies selected source work through native NMIs from seeded phase.
Remaining AI/world work, physical input/raster/audio integration, complete-game
resident capacity and playable gameplay are not completion claims here.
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
from disassemble import decode
from generate_timed_actions import ENTRIES,TABLES,SLOTS,graph,targets
from rom import ROOT,Rom,source_rom,write_if_changed
from timed_actions_vectors import cases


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
    rom=Rom.read(source_rom());parent=load('data/tests/timed-services-summary.json')
    assert parent['passed'] and parent['rom_sha256']==rom.digest and parent['cases']==816
    assert parent['tool_sha256']==h(ROOT/'tools/summarize_timed_services.py');hashes(parent['bindings'])
    directory=ROOT/'data/native/timed-actions';meta=load(directory/'manifest.json');nodes=graph(rom)
    assert meta['rom_sha256']==rom.digest and meta['tool_sha256']==h(bind('tools/generate_timed_actions.py'))
    assert meta['decoder_sha256']==h(bind('tools/disassemble.py'))
    assert meta['timing_table_sha256']==h(bind(sys.modules[MPU.__module__].__file__))
    assert meta['output_sha256']==h(bind(directory/'actions.S'))
    assert meta['entries']=={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()} and len(ENTRIES)==33
    assert meta['post_instruction_work'] and not meta['source_opcode_fetch'] and not meta['source_pc_dispatch']
    assert meta['resolved_dispatch_tables']=={str(pc):targets(rom,pc) for pc in TABLES}
    assert len(meta['source_instructions'])==len(nodes)==1949
    assert sum(len(bytes.fromhex(row['bytes'])) for row in meta['source_instructions'])==3902
    for row in meta['source_instructions']:
        name,mode,raw,operand,target=decode(rom.prg,row['pc'])
        assert (name,mode,raw.hex(),MPU.cycletime[raw[0]])==(row['mnemonic'],row['mode'],row['bytes'],row['base_cycles'])
        assert row['prg_offset']==row['pc']-0x8000 and row['rom_file_offset']==row['pc']-0x8000+16
    for caller,(target,escape) in SLOTS.items():
        assert meta['nonlocal_returns'][str(caller)]==dict(target=target,first_pla=escape,source_return_address=caller+2)
    fmt=load(directory/'verification.json')
    assert fmt['passed'] and fmt['tool_sha256']==h(bind('tools/verify_timed_actions.py'))
    assert fmt['assembly_sha256']==h(directory/'actions.S') and fmt['manifest_sha256']==h(directory/'manifest.json')
    assert fmt['source_sites']==1949 and fmt['native_helper_forms']==57 and fmt['nonlocal_return_specializations']==6
    assert fmt['indirect_pointer_latched_before_work'] and not fmt['source_opcode_fetch'] and not fmt['source_pc_dispatch']
    d=ROOT/'data/tests/timed-actions';fixture=load(d/'fixture.json');hashes(fixture['signature']['inputs'])
    for name,digest in fixture['images'].items():assert h(bind(d/name))==digest,name
    assert set(fixture['images'])=={'timed-actions.elf','timed-actions.hex','timed-actions.uze'}
    assert fixture['signature']['compiler_sha256']==h(bind(shutil.which(args.avr_prefix+'gcc')))
    symbols={parts[2] for line in subprocess.check_output([args.avr_prefix+'nm',str(d/'timed-actions.elf')],text=True).splitlines() if len(parts:=line.split())==3}
    assert not symbols&{'spy_gfx_wait','spy_gfx_sample','spy_palette_delay'},'Legacy injected wait/sample providers must not be linked'
    objcopy=bind(Path(shutil.which(args.avr_prefix+'objcopy')).resolve())
    with tempfile.TemporaryDirectory(prefix='spy-actions-package-',dir='/tmp') as tmp:
        binary=Path(tmp)/'program.bin'
        subprocess.run([str(objcopy),'-O','binary','-R','.eeprom',str(d/'timed-actions.elf'),str(binary)],check=True)
        program=binary.read_bytes()
    uze=(d/'timed-actions.uze').read_bytes();payload=(ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert uze[:8]==b'UZEBOX\1\0' and struct.unpack_from('<I',uze,8)[0]==len(program)<=61440
    assert uze[512:512+len(program)]==program and struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)
    assert uze[512+len(program):0xf200]==b'\xff'*(61440-len(program))
    assert struct.unpack_from('<I',uze,405)[0]==len(payload) and uze[0xf200:]==payload
    reports={};all_results=[];covered=set();branches=set();dispatches=set();abi=set();replays=0;edge_count=0
    expected_edges=['phase-error','recovery-after-phase-error','unsupported-foreground-io','recovery-after-unsupported-foreground-io','reentry']
    for suite,count in (('services',816),('players',3623),('actions',2264)):
        r=load(d/(suite+'.json'));reports[suite]=r;specs=cases(rom,suite)
        assert r['passed'] and r['suite']==suite and r['cases']==len(r['results'])==len(specs)==count
        assert r['tool_sha256']==h(bind('tools/check_timed_actions.py')) and r['rom_sha256']==rom.digest
        assert r['fixture_elf_sha256']==h(d/'timed-actions.elf') and r['fixture_manifest_sha256']==h(d/'fixture.json')
        assert r['phase_report_sha256']==h(ROOT/'data/tests/source-phase/report.json')
        assert r['native_nmi_fixture_sha256']==h(ROOT/'data/tests/source-nmi/fixture.json')
        assert r['reference_sha256']==h(ROOT/'data/reference-source-phase/reference')
        assert r['emulator_sha256']==h(bind(Path(args.emulator).resolve()))
        hashes(r['sources']);assert r['sources']==fixture['signature']['inputs']
        assert [(row['name'],row['entry'],row['a']) for row in r['results']]==[(row['name'],row['entry'],row['a']) for row in specs]
        assert r['abi_checked']==sorted(meta['entries'][str(pc)] for pc in {row['entry'] for row in specs})
        abi.update(r['abi_checked']);assert r['snapshot_replays']==len(range(0,count,127));replays+=r['snapshot_replays']
        assert r['edge_cases']==expected_edges;edge_count+=len(r['edge_cases'])
        assert r['foreground_instructions']==sum(row['work_instructions'] for row in r['results'])
        assert r['phase_derived_nmi_events']==sum(row['nmi_events'] for row in r['results'])
        for key in ('input_deadlines','input_bus_timing','input_nmi_duration','shortened_source_waits','power_on_sync_qualified',
                    'nested_source_nmi_qualified','whole_game_work_covered','live_gameplay_integrated','physical_irq_qualified'):
            assert r[key] is False,(suite,key)
        covered.update(r['source_pcs']);branches.update(tuple(row) for row in r['branch_outcomes']);dispatches.update(tuple(row) for row in r['dispatch_targets'])
        all_results+=r['results']
    assert len(all_results)==6703 and replays==54 and edge_count==15 and abi==set(meta['entries'].values())
    from check_timed_actions_aliases import vectors as alias_vectors
    alias=load(d/'aliases.json');alias_specs=alias_vectors(rom)
    assert alias['passed'] and alias['suite']=='aliases' and alias['cases']==len(alias_specs)==10
    assert alias['tool_sha256']==h(ROOT/'tools/check_timed_actions.py')
    assert alias['fixture_manifest_sha256']==h(d/'fixture.json') and alias['fixture_elf_sha256']==h(d/'timed-actions.elf')
    assert alias['vector_factory_sha256']==h(bind('tools/check_timed_actions_aliases.py'))
    payload=b''.join(row['name'].encode()+b'\0'+bytes([row['a'],row['x'],row['y'],row['carry']])+row['before'] for row in alias_specs)
    assert alias['vector_payload_sha256']==sha256(payload).hexdigest()
    hashes(alias['sources']);extra=str((ROOT/'tools/check_timed_actions_aliases.py').resolve())
    assert {p:digest for p,digest in alias['sources'].items() if p!=extra}==fixture['signature']['inputs']
    assert [(row['name'],row['entry'],row['a']) for row in alias['results']]==[(row['name'],row['entry'],row['a']) for row in alias_specs]
    assert alias['snapshot_replays']==1 and alias['edge_cases']==expected_edges
    for key in ('phase_report_sha256','native_nmi_fixture_sha256','reference_sha256','emulator_sha256','rom_sha256'):
        assert alias[key]==reports['actions'][key],key
    for key in ('input_deadlines','input_bus_timing','input_nmi_duration','shortened_source_waits','power_on_sync_qualified',
                'nested_source_nmi_qualified','whole_game_work_covered','live_gameplay_integrated','physical_irq_qualified'):
        assert alias[key] is False,key
    covered.update(alias['source_pcs']);branches.update(tuple(row) for row in alias['branch_outcomes']);dispatches.update(tuple(row) for row in alias['dispatch_targets'])
    all_results+=alias['results'];reports['aliases']=alias;replays+=1;edge_count+=5
    assert len(all_results)==6713 and replays==55 and edge_count==20
    assert covered<=set(nodes)
    wanted_branches={(pc,taken) for pc,row in nodes.items() if row[1]=='r' for taken in (False,True)}
    wanted_dispatch={(pc,target) for pc in TABLES for target in targets(rom,pc)}
    assert branches<=wanted_branches and dispatches<=wanted_dispatch
    checked_helpers={fmt['helper_by_source_pc'][str(pc)] for pc in covered if str(pc) in fmt['helper_by_source_pc']}
    assert checked_helpers==set(meta['static_native_helpers'])
    assert {(0x874a,True),(0x87b6,True),(0xdd80,True)}<=branches
    # All six item-slot return escapes are checked with an NMI at each PLA.
    escape_cases=[]
    for caller,(target,escape) in SLOTS.items():
        for pc in (escape,escape+1):
            matching=[row for row in reports['actions']['results'] if row['name'].endswith(f'-nmi-after-{pc:04x}')]
            assert len(matching)==1 and matching[0]['nmi_after_pcs']==[pc]
            escape_cases.append(matching[0]['name'])
    normal_sha=h(bind('default/SpyVsSpy.uze'));assert normal_sha==parent['normal_uze_sha256']=='dd4350fff70959c0a9924713803a67957da06f963c0859904f951c78f6687d3a'
    bind('default/Makefile.timed-actions');bind(__file__);bind(source_rom())
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,bindings=bindings,
        native_entry_points=33,compiled_source_instructions=1949,compiled_source_bytes=3902,cases=len(all_results),
        suite_cases={key:r['cases'] for key,r in reports.items()},snapshots_replayed=replays,edge_checks=edge_count,
        source_instructions_covered=len(covered),missing_source_pcs=sorted(set(nodes)-covered),
        branch_outcomes_covered=len(branches),missing_branch_outcomes=sorted(wanted_branches-branches),
        native_dispatch_targets_covered=len(dispatches),missing_dispatch_targets=sorted(wanted_dispatch-dispatches),
        native_helper_forms=57,helper_forms_covered=len(checked_helpers),missing_helper_forms=sorted(set(meta['static_native_helpers'])-checked_helpers),
        exact_nonlocal_interrupt_boundaries=escape_cases,foreground_instructions=sum(row['work_instructions'] for row in all_results),
        foreground_cycles=sum(row['foreground_cycles'] for row in all_results),phase_derived_nmi_events=sum(row['nmi_events'] for row in all_results),
        bus_accesses=sum(row['bus_accesses'] for row in all_results),wait_poll_instructions=sum(row['wait_poll_instructions'] for row in all_results),
        fixture_flash_bytes=len(program),fixture_application_margin_bytes=61440-len(program),fixture_payload_bytes=len(payload),
        fixture_single_padded_uze_verified=True,one_shared_fixture_image=True,source_opcode_fetch=False,source_pc_dispatch=False,
        input_deadlines=False,input_bus_timing=False,input_nmi_duration=False,shortened_source_waits=False,
        complete_game_resident_fit_qualified=False,physical_irq_qualified=False,live_gameplay_integrated=False,
        normal_uze_sha256=normal_sha,normal_package_changed=False)
    write_if_changed(ROOT/'data/tests/timed-actions-summary.json',json.dumps(report,indent=2)+'\n')
    print(f"PASS: {len(all_results)} combined timed cases; {len(program)} resident flash bytes; {report['phase_derived_nmi_events']} derived NMIs",flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
