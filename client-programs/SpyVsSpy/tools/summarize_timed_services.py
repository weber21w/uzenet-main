#!/usr/bin/env python3
"""Bind native timed serial polling, all graphics services and autonomous NMIs.

Every foreground instruction and bus record is compared using counted FNV-1a64
digests plus complete non-stack source RAM, device/video/phase state and
register results. This seeded-state proof uses an explicit logical serial-pin
fixture; physical input-device latency, raster coexistence and gameplay are open.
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
from generate_timed_services import ENTRIES,TABLES,graph,targets
from rom import ROOT,Rom,source_rom,write_if_changed
from timed_services_vectors import cases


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
    rom=Rom.read(source_rom());parent=load('data/tests/timed-players-summary.json')
    assert parent['passed'] and parent['rom_sha256']==rom.digest
    assert parent['tool_sha256']==h(ROOT/'tools/summarize_timed_players.py');hashes(parent['bindings'])
    meta=load('data/native/timed-services/manifest.json');nodes=graph(rom)
    assert meta['rom_sha256']==rom.digest and meta['tool_sha256']==h(bind('tools/generate_timed_services.py'))
    assert meta['decoder_sha256']==h(bind('tools/disassemble.py'))
    assert meta['timing_table_sha256']==h(bind(sys.modules[MPU.__module__].__file__))
    assert meta['output_sha256']==h(bind('data/native/timed-services/services.S'))
    assert meta['entries']=={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()}
    assert meta['post_instruction_work'] and not meta['source_opcode_fetch']
    assert meta['resolved_dispatch_tables']=={str(pc):dict(address=TABLES[pc][0],targets=targets(rom,pc)) for pc in TABLES}
    # Native indirect dispatch follows the work callback. This commutes with
    # the selected interrupt because the original NMI graph cannot write its
    # $5E/$5F pointer (including RAM mirrors and indexed-address carry).
    nmi=load('data/native/source-nmi/manifest.json')
    for row in nmi['source_instructions']:
        if row['mnemonic'] not in ('STA','STX','STY','INC','DEC','ASL','LSR','ROL','ROR') or row['mode']=='a':continue
        name,mode,raw,operand,target=decode(rom.prg,row['pc'])
        assert mode in ('z','w','wx'),('Review NMI dispatch-pointer aliasing',row['pc'],mode)
        addresses=range(operand,operand+(256 if mode=='wx' else 1))
        assert not {a&2047 for a in addresses if a<0x2000}&{0x5e,0x5f},row['pc']
    assert len(meta['source_instructions'])==len(nodes)==575
    assert sum(len(bytes.fromhex(row['bytes'])) for row in meta['source_instructions'])==1156
    for row in meta['source_instructions']:
        name,mode,raw,operand,target=decode(rom.prg,row['pc'])
        assert (name,mode,raw.hex(),MPU.cycletime[raw[0]])==(row['mnemonic'],row['mode'],row['bytes'],row['base_cycles'])
        assert row['prg_offset']==row['pc']-0x8000 and row['rom_file_offset']==row['pc']-0x8000+16
    p=ROOT/'data/tests/timed-services/report.json';r=load(p)
    assert r['passed'] and r['tool_sha256']==h(ROOT/'tools/check_timed_services.py') and r['rom_sha256']==rom.digest
    hashes(r['sources'])
    assert r['fixture_elf_sha256']==h(bind(p.parent/'timed-services.elf'))
    objcopy=bind(Path(shutil.which(args.avr_prefix+'objcopy')).resolve())
    with tempfile.TemporaryDirectory(prefix='spy-timed-services-',dir='/tmp') as tmp:
        binary=Path(tmp)/'program.bin'
        subprocess.run([str(objcopy),'-O','binary','-R','.eeprom',str(p.parent/'timed-services.elf'),str(binary)],check=True)
        program=binary.read_bytes()
    uze=bind(p.parent/'timed-services.uze').read_bytes();bind(p.parent/'timed-services.hex')
    payload=(ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert uze[:8]==b'UZEBOX\1\0' and struct.unpack_from('<I',uze,8)[0]==len(program)<=61440
    assert uze[512:512+len(program)]==program and struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)
    assert uze[512+len(program):0xf200]==b'\xff'*(61440-len(program))
    assert struct.unpack_from('<I',uze,405)[0]==len(payload) and uze[0xf200:]==payload
    assert r['phase_report_sha256']==h(ROOT/'data/tests/source-phase/report.json')
    assert r['native_nmi_fixture_sha256']==h(ROOT/'data/tests/source-nmi/fixture.json')
    assert r['reference_sha256']==h(ROOT/'data/reference-source-phase/reference')
    assert r['emulator_sha256']==h(bind(Path(args.emulator).resolve()))
    specs=list(cases(rom));assert r['cases']==len(r['results'])==len(specs)==815
    assert [(row['name'],row['entry'],row['a']) for row in r['results']]==[(row['name'],row['entry'],row['a']) for row in specs]
    assert r['abi_checked']==sorted(meta['entries'].values())
    assert r['snapshot_replays']==len(range(0,len(specs),127))==7
    assert r['edge_cases']==['phase-error','recovery-after-phase-error','unsupported-foreground-io','recovery-after-unsupported-foreground-io','reentry']
    supplement=load('data/tests/timed-services/palette-edge.json');hashes(supplement['sources'])
    assert supplement['passed'] and supplement['cases']==1 and supplement['snapshot_replays']==1
    assert supplement['results'][0]['name']=='palette-edge-8f' and supplement['results'][0]['a']==0
    assert supplement['tool_sha256']==r['tool_sha256']
    assert supplement['vector_factory_sha256']==h(bind('tools/check_timed_services_palette.py'))
    vector=next(row for row in specs if row['name']=='clear-high-palette-bytes')
    state=bytearray(vector['before']);state[0x55a]=state[0x56a]=0x8f
    assert supplement['vector_source_ram_sha256']==sha256(state).hexdigest()
    assert supplement['fixture_elf_sha256']==h(bind(p.parent/'palette-image/timed-services.elf'))
    assert bind(p.parent/'palette-image/timed-services.uze').read_bytes()==uze
    bind(p.parent/'palette-image/timed-services.hex')
    with tempfile.TemporaryDirectory(prefix='spy-service-palette-',dir='/tmp') as tmp:
        binary=Path(tmp)/'program.bin'
        subprocess.run([str(objcopy),'-O','binary','-R','.eeprom',str(p.parent/'palette-image/timed-services.elf'),str(binary)],check=True)
        assert binary.read_bytes()==program
    for key in ('phase_report_sha256','native_nmi_fixture_sha256','reference_sha256','emulator_sha256','rom_sha256','edge_cases'):
        assert supplement[key]==r[key],key
    assert supplement['abi_checked']==[meta['entries'][str(0x8f37)]]
    covered=set(r['source_pcs'])|set(supplement['source_pcs']);assert covered==set(nodes)
    wanted={(pc,taken) for pc,row in nodes.items() if row[1]=='r' for taken in (False,True)}
    branches={tuple(row) for item in (r,supplement) for row in item['branch_outcomes']}
    assert branches==wanted and len(wanted)==60
    selected={row['a'] for row in r['results'] if row['entry']==0x8f37};assert selected==set(range(17))
    dispatch_wanted={(pc,target) for pc in TABLES for target in targets(rom,pc)}
    assert {tuple(row) for row in r['dispatch_targets']}==dispatch_wanted
    assert r['foreground_instructions']==sum(row['work_instructions'] for row in r['results'])
    assert r['phase_derived_nmi_events']==sum(row['nmi_events'] for row in r['results'])>0
    for key in ('input_deadlines','input_bus_timing','input_nmi_duration','shortened_source_waits','power_on_sync_qualified',
                'nested_source_nmi_qualified','whole_game_work_covered','live_gameplay_integrated','physical_irq_qualified'):
        assert r[key] is False and supplement[key] is False,key
    normal_sha=h(bind('default/SpyVsSpy.uze'));assert normal_sha==parent['normal_uze_sha256']=='dd4350fff70959c0a9924713803a67957da06f963c0859904f951c78f6687d3a'
    bind('default/Makefile.timed-services');bind(__file__);bind(source_rom())
    all_results=r['results']+supplement['results']
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,bindings=bindings,
        native_entry_points=len(ENTRIES),compiled_source_instructions=575,compiled_source_bytes=1156,cases=r['cases']+1,
        baseline_cases=r['cases'],palette_corner_cases=1,
        snapshots_replayed=r['snapshot_replays']+1,edge_cases=len(r['edge_cases'])+len(supplement['edge_cases']),source_instructions_covered=len(covered),
        missing_source_pcs=sorted(set(nodes)-covered),branch_outcomes_covered=len(branches),
        missing_branch_outcomes=sorted(wanted-branches),
        native_dispatch_targets_covered=len(dispatch_wanted),graphics_services=sorted(selected),
        dispatch_pointer_immutable_across_selected_nmi=True,
        foreground_instructions=sum(row['work_instructions'] for row in all_results),foreground_cycles=sum(row['foreground_cycles'] for row in all_results),
        phase_derived_nmi_events=sum(row['nmi_events'] for row in all_results),bus_accesses=sum(row['bus_accesses'] for row in all_results),
        wait_poll_instructions=sum(row['wait_poll_instructions'] for row in all_results),state_digests=[r['state_digest'],supplement['state_digest']],
        fixture_flash_bytes=len(program),fixture_package_bytes=len(uze),fixture_payload_bytes=len(payload),fixture_single_padded_uze_verified=True,
        output_digest='FNV-1a64 with independent record counts; no fixed trace buffer limit',
        input_deadlines=False,input_bus_timing=False,input_nmi_duration=False,shortened_source_waits=False,
        logical_serial_input_fixture=True,physical_input_device_qualified=False,whole_game_work_covered=False,
        live_gameplay_integrated=False,physical_irq_qualified=False,complete_stack_bound_qualified=False,
        normal_uze_sha256=normal_sha,normal_package_changed=False)
    write_if_changed(ROOT/'data/tests/timed-services-summary.json',json.dumps(report,indent=2)+'\n')
    print(f"PASS: {report['cases']} timed controller/graphics cases, all 575 source instructions/60 branch outcomes, {report['phase_derived_nmi_events']} autonomous NMIs",flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
