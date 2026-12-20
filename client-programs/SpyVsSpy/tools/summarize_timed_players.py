#!/usr/bin/env python3
"""Bind timed native player input/overlap instruction and autonomous NMI proofs.

Selected foreground routines are qualified from seeded state. Remaining game
work, general raw controller polling, startup, active raster coexistence and
live gameplay are not qualified by this component proof.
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
from generate_timed_players import ENTRIES,graph
from rom import ROOT,Rom,source_rom,write_if_changed
from timed_players_vectors import cases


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
    rom=Rom.read(source_rom());phase=load('data/tests/source-phase-summary.json')
    assert phase['passed'] and phase['rom_sha256']==rom.digest and phase['seeded_ntsc_phase_qualified']
    assert phase['tool_sha256']==h(ROOT/'tools/summarize_source_phase.py');hashes(phase['bindings'])
    meta=load('data/native/timed-players/manifest.json');nodes=graph(rom)
    assert meta['rom_sha256']==rom.digest and meta['tool_sha256']==h(bind('tools/generate_timed_players.py'))
    assert meta['decoder_sha256']==h(bind('tools/disassemble.py'))
    assert meta['timing_table_sha256']==h(bind(sys.modules[MPU.__module__].__file__))
    assert meta['output_sha256']==h(bind('data/native/timed-players/players.S'))
    assert meta['entries']=={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()}
    assert meta['post_instruction_work'] and not meta['indirect_dispatch'] and not meta['source_opcode_fetch']
    assert len(meta['source_instructions'])==len(nodes)==241
    assert sum(len(bytes.fromhex(row['bytes'])) for row in meta['source_instructions'])==494
    for row in meta['source_instructions']:
        name,mode,raw,operand,target=decode(rom.prg,row['pc'])
        assert (name,mode,raw.hex(),MPU.cycletime[raw[0]])==(row['mnemonic'],row['mode'],row['bytes'],row['base_cycles'])
        assert row['prg_offset']==row['pc']-0x8000 and row['rom_file_offset']==row['pc']-0x8000+16
    p=ROOT/'data/tests/timed-players/report.json';r=load(p)
    assert r['passed'] and r['tool_sha256']==h(ROOT/'tools/check_timed_players.py') and r['rom_sha256']==rom.digest
    hashes(r['sources'])
    assert r['fixture_elf_sha256']==h(bind(p.parent/'timed-players.elf'))
    # Bind the packaged executable to the checked ELF and its single attached
    # payload, rather than accepting an unrelated/stale emulator package.
    objcopy=bind(Path(shutil.which(args.avr_prefix+'objcopy')).resolve())
    with tempfile.TemporaryDirectory(prefix='spy-timed-players-',dir='/tmp') as tmp:
        binary=Path(tmp)/'program.bin'
        subprocess.run([str(objcopy),'-O','binary','-R','.eeprom',str(p.parent/'timed-players.elf'),str(binary)],check=True)
        program=binary.read_bytes()
    uze=bind(p.parent/'timed-players.uze').read_bytes();bind(p.parent/'timed-players.hex')
    payload=(ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert uze[:8]==b'UZEBOX\1\0' and struct.unpack_from('<I',uze,8)[0]==len(program)<=61440
    assert uze[512:512+len(program)]==program and struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)
    assert uze[512+len(program):0xf200]==b'\xff'*(61440-len(program))
    assert struct.unpack_from('<I',uze,405)[0]==len(payload) and uze[0xf200:]==payload
    assert r['phase_report_sha256']==h(ROOT/'data/tests/source-phase/report.json')
    assert r['native_nmi_fixture_sha256']==h(ROOT/'data/tests/source-nmi/fixture.json')
    assert r['reference_sha256']==h(ROOT/'data/reference-source-phase/reference')
    assert r['emulator_sha256']==h(bind(Path(args.emulator).resolve()))
    specs=list(cases());assert r['cases']==len(r['results'])==len(specs)==3623
    assert [(row['name'],row['entry']) for row in r['results']]==[(row[0],row[1]) for row in specs]
    assert r['abi_checked']==sorted(meta['entries'].values())
    assert r['snapshot_replays']==len(range(0,len(specs),127))==29
    assert r['edge_cases']==['phase-error','recovery-after-phase-error','trace-overflow','recovery-after-trace-overflow','reentry']
    assert set(r['source_pcs'])==set(nodes)
    wanted={(pc,taken) for pc,row in nodes.items() if row[1]=='r' for taken in (False,True)}
    assert {tuple(row) for row in r['branch_outcomes']}==wanted and len(wanted)==46
    assert r['foreground_instructions']==sum(row['work_instructions'] for row in r['results'])
    assert r['phase_derived_nmi_events']==sum(row['nmi_events'] for row in r['results'])>0
    for row in r['results']:
        assert 0<row['work_instructions']<=2048 and 0<=row['nmi_events']<=4
        assert row['source_cycles']>=2*row['work_instructions']
    for key in ('input_deadlines','input_bus_timing','input_nmi_duration','power_on_sync_qualified',
                'nested_source_nmi_qualified','whole_game_work_covered','live_gameplay_integrated','physical_irq_qualified'):
        assert r[key] is False,key
    normal_sha=h(bind('default/SpyVsSpy.uze'));assert normal_sha==phase['normal_uze_sha256']=='dd4350fff70959c0a9924713803a67957da06f963c0859904f951c78f6687d3a'
    bind('default/Makefile.timed-players');bind(__file__);bind(source_rom())
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,bindings=bindings,
        native_entry_points=len(ENTRIES),compiled_source_instructions=241,compiled_source_bytes=494,
        cases=r['cases'],snapshots_replayed=r['snapshot_replays'],edge_cases=len(r['edge_cases']),
        source_instructions_covered=len(r['source_pcs']),branch_outcomes_covered=len(wanted),
        foreground_instructions=r['foreground_instructions'],foreground_cycles=r['foreground_cycles'],
        phase_derived_nmi_events=r['phase_derived_nmi_events'],
        fixture_flash_bytes=len(program),fixture_package_bytes=len(uze),fixture_payload_bytes=len(payload),
        fixture_single_padded_uze_verified=True,
        instruction_trace_sha256=r['instruction_trace_sha256'],state_digest=r['state_digest'],
        input_deadlines=False,input_bus_timing=False,input_nmi_duration=False,whole_game_work_covered=False,
        live_gameplay_integrated=False,physical_irq_qualified=False,complete_stack_bound_qualified=False,
        normal_uze_sha256=normal_sha,normal_package_changed=False)
    write_if_changed(ROOT/'data/tests/timed-players-summary.json',json.dumps(report,indent=2)+'\n')
    print(f"PASS: {r['cases']} timed player cases, all 241 source instructions/all 46 branch outcomes, {r['phase_derived_nmi_events']} autonomous NMIs",flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
