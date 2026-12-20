#!/usr/bin/env python3
"""Bind source-equivalence, retained-renderer and continuous-raster observations.

Seeded emulator paths are qualified here. Full speed, complete gameplay, audio,
rollback, power-on source alignment and real-board timing remain unqualified.
"""
import argparse
import ast
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from generate_timed_tail import ENTRIES,TABLES,targets,graph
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
        for p,digest in rows.items():assert h(bind(p))==digest,('stale input',p)
    def package(elf,uze):
        with tempfile.TemporaryDirectory(prefix='spy-owned-',dir='/tmp') as tmp:
            binary=Path(tmp)/'program.bin'
            subprocess.run([args.avr_prefix+'objcopy','-O','binary','-R','.eeprom',str(bind(elf)),str(binary)],check=True)
            program=binary.read_bytes()
        raw=bind(uze).read_bytes();payload=bind('data/SpyVsSpy.dat').read_bytes()
        assert raw[:8]==b'UZEBOX\1\0' and struct.unpack_from('<I',raw,8)[0]==len(program)<=61440
        assert raw[512:512+len(program)]==program and struct.unpack_from('<I',raw,334)[0]==zlib.crc32(program)
        assert raw[512+len(program):0xf200]==b'\xff'*(61440-len(program))
        assert raw[0xf200:]==payload and struct.unpack_from('<I',raw,405)[0]==len(payload)
        return dict(program_bytes=len(program),package_bytes=len(raw),payload_bytes=len(payload),uze_sha256=h(uze),elf_sha256=h(elf))
    def component(path,elf):
        r=load(path);assert r['passed'];hashes(r['sources'])
        if 'emulator_sha256' in r:assert r['emulator_sha256']==h(bind(Path(args.emulator).resolve()))
        assert r.get('fixture_elf_sha256',r.get('elf_sha256'))==h(bind(elf))
        return r
    rom=Rom.read(source_rom());assert rom.digest=='7ca704e6f27087185b768240160c64fd56341335d154ce5104b46804330f8e0a'
    phase=component('data/tests/source-phase-lines/report.json','data/tests/source-phase-lines/source-phase-lines.elf')
    assert phase['cases']==26809 and phase['reference_sha256']==h(bind('data/reference-source-phase/reference'))
    apu=component('data/tests/apu-fast/report.json','data/tests/apu-fast/apu-fast.elf')
    assert apu['operations']==57980
    assert apu['reference_executable_sha256']==h(bind('data/tests/apu-fast/reference'))
    render=component('data/tests/owned-render/report.json','data/tests/owned-render/owned-render.elf');hashes(render['bindings'])
    assert len(render['results'])==49 and render['pixels']==4766720 and len(render['rejected'])==1
    assert not any(render[k] for k in ('dirty_masks_supplied','admission_supplied','tile_capacity_limit','palette_reduction','frame_deadline_qualified'))
    assert render['source_view']==[48,8,208,232]
    assert all(r['replay_writes']==0 for r in render['results'])
    raster=component('data/tests/owned-video/report.json','data/tests/owned-video/owned-video.elf')
    assert raster['pixels']==35840 and raster['source_ram_unchanged'] and raster['published_spi_unchanged']
    assert len(raster['rows'])==224 and all(r['start']==575 for r in raster['rows'])
    assert all(b['line_start']-a['line_start']==1820 for a,b in zip(raster['rows'],raster['rows'][1:]))
    meta=load('data/native/timed-tail/manifest.json');nodes=graph(rom)
    for field,p in (('generator_sha256','tools/generate_timed_tail.py'),('emitter_sha256','tools/dense_tail_codegen.py'),
            ('decoder_sha256','tools/disassemble.py'),('timing_table_sha256',sys.modules[MPU.__module__].__file__),
            ('output_sha256','data/native/timed-tail/world.S')):assert meta[field]==h(bind(p)),field
    assert meta['rom_sha256']==rom.digest and len(meta['source_instructions'])==len(nodes)==8819
    assert meta['direct_resident_ram'] and meta['tail_instruction_work'] and meta['constant_rom_reads']
    assert meta['entries']=={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()}
    assert meta['resolved_dispatch_tables']=={str(pc):targets(rom,pc) for pc in TABLES}
    fmt=load('data/native/timed-tail/verification.json')
    assert fmt['passed'] and fmt['tool_sha256']==h(bind('tools/verify_timed_tail.py'))
    assert fmt['assembly_sha256']==meta['output_sha256'] and fmt['manifest_sha256']==h(ROOT/'data/native/timed-tail/manifest.json')
    assert fmt['source_sites']==len(nodes) and not fmt['source_opcode_fetch'] and not fmt['source_pc_dispatch']
    d=ROOT/'data/tests/timed-tail';fixture=load(d/'fixture.json');hashes(fixture['signature']['inputs'])
    assert fixture['signature']['compiler_sha256']==h(bind(shutil.which(args.avr_prefix+'gcc')))
    for name,digest in fixture['images'].items():assert h(bind(d/name))==digest,name
    reports={};pcs=set();branches=set();dispatches=set();abi=set();results=[];replays=0;edges=0
    for suite,count in (('services',816),('players',3623),('actions',2264),('ai',239),('world',48),('aliases',10)):
        r=load(d/(suite+'.json'));assert r['passed'] and r['suite']==suite and r['cases']==len(r['results'])==count
        assert r['tool_sha256']==h(bind('tools/check_timed_tail.py')) and r['rom_sha256']==rom.digest
        assert r['fixture_manifest_sha256']==h(d/'fixture.json') and r['fixture_elf_sha256']==h(d/'timed-tail.elf')
        assert r['emulator_sha256']==h(bind(Path(args.emulator).resolve()))
        assert r['reference_sha256']==h(bind('data/reference-source-phase/reference'))
        assert r['native_nmi_fixture_sha256']==h(bind('data/tests/source-nmi/fixture.json'))
        assert r['phase_report_sha256']==h(bind('data/tests/source-phase/report.json'))
        hashes(r['sources']);inputs=dict(r['sources'])
        if suite=='aliases':
            p=bind('tools/check_timed_tail_aliases.py');assert r['vector_factory_sha256']==h(p);inputs.pop(str(p.resolve()))
        assert inputs==fixture['signature']['inputs']
        assert not any(r[k] for k in ('input_deadlines','input_bus_timing','input_nmi_duration','shortened_source_waits','power_on_sync_qualified',
            'nested_source_nmi_qualified','whole_game_work_covered','live_gameplay_integrated','physical_irq_qualified'))
        assert r['foreground_instructions']==sum(v['work_instructions'] for v in r['results'])
        assert r['phase_derived_nmi_events']==sum(v['nmi_events'] for v in r['results'])
        reports[suite]=dict(cases=count,foreground_instructions=r['foreground_instructions'],nmi_events=r['phase_derived_nmi_events'])
        pcs.update(r['source_pcs']);branches.update(map(tuple,r['branch_outcomes']));dispatches.update(map(tuple,r['dispatch_targets']));abi.update(r['abi_checked'])
        results+=r['results'];replays+=r['snapshot_replays'];edges+=len(r['edge_cases'])
    fixture_package=package(d/'timed-tail.elf',d/'timed-tail.uze')
    live=component('data/tests/live-owned/report.json','default/SpyLiveOwned.elf')
    live_package=package(ROOT/'default/SpyLiveOwned.elf',ROOT/'default/SpyLiveOwned.uze')
    assert live['uze_sha256']==live_package['uze_sha256'] and live['compiler_sha256']==fixture['signature']['compiler_sha256']
    assert live['pixels']==len(live['frames'])*35840 and live['beam_pixels']==35840 and len(live['beam_rows'])==224
    assert len(live['frames'])>=8 and live['continuous_scanout'] and live['stack_guard']>=16
    fields=live['physical_fields'];assert len(fields)>100 and all(b['cycle']-a['cycle']==476840 for a,b in zip(fields,fields[1:]))
    assert all(live['profile_hits'].values())
    profile=load('data/tests/live-owned-profile/report.json');assert profile['passed'];hashes(profile['sources'])
    assert profile['emulator_sha256']==h(args.emulator) and len(profile['reports'])==3
    vectors=load('data/native/live-owned/vectors.json');assert vectors['passed'] and vectors['nonvector_bytes_unchanged']
    assert vectors['output_elf_sha256']==live_package['elf_sha256'] and vectors['tool_sha256']==h(bind('tools/fix_owned_vectors.py'))
    sy={p[2]:int(p[0],16)&65535 for l in subprocess.check_output([args.avr_prefix+'nm','-n',str(ROOT/'default/SpyLiveOwned.elf')],text=True).splitlines() if len(p:=l.split())==3}
    assert sy['ram_tiles']==0x100 and sy['spy_owned_lut']==0x900 and sy['spy_owned_context']==sy['__bss_start']==0xd01
    assert sy['__bss_end']<0x1000
    # Evaluate only integer layout expressions, directly from the runtime header.
    layout={}
    def value(n):
        if isinstance(n,ast.Constant) and isinstance(n.value,int):return n.value
        if isinstance(n,ast.Name):return layout[n.id]
        if isinstance(n,ast.BinOp) and isinstance(n.op,(ast.Add,ast.Mult)):
            a,b=value(n.left),value(n.right);return a+b if isinstance(n.op,ast.Add) else a*b
        raise AssertionError(('unexpected layout expression',ast.dump(n)))
    for name,expression in re.findall(r'^#define (SPY_OWNED_\w+) (.+)$',bind('src/owned_config.h').read_text(),re.M):layout[name]=value(ast.parse(expression,mode='eval').body)
    assert layout['SPY_OWNED_READ_END']<=0x20000 and layout['SPY_OWNED_FRONT1']==0x1aec0 and layout['SPY_OWNED_WORK_BYTES']==256
    branch_total={(pc,outcome) for pc,row in nodes.items() if row[1]=='r' for outcome in (False,True)}
    targets_total={(pc,t) for pc in TABLES for t in targets(rom,pc)}
    intervals=[r['publication_cycles'] for r in live['frames'] if 'publication_cycles' in r]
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
        live_distinct_pictures=len({r['image_sha256'] for r in live['frames']}),live_pixels_checked=live['pixels'],
        live_beam_pixels_checked=live['beam_pixels'],live_stack_guard_bytes=live['stack_guard'],
        publication_avr_cycles=intervals,publication_milliseconds=[c/28636.36 for c in intervals],
        native_stage_measurements=live['frames'],source_view=live['source_view'],physical_fields=len(fields),physical_field_cycles=476840,
        native_profile_hits=live['profile_hits'],native_instruction_profiles=profile['reports'],phase_comparisons=phase['cases'],apu_operations=apu['operations'],apu_emulator_identity_bound=('emulator_sha256' in apu),
        retained_pairs=len(render['results']),retained_rejections=render['rejected'],retained_pixels=render['pixels'],
        raster_pixels=raster['pixels'],spi_layout=layout,spi_minimum_bytes=131072,spi_allocation_high_water=layout['SPY_OWNED_READ_END'],
        internal_source_ram=[0x100,0x900],internal_palette_lut=[0x900,0xd01],native_bss=[sy['__bss_start'],sy['__bss_end']],
        source_logic_between_visible_fields=True,source_logic_inside_visible_field=False,no_blanking_emulated=True,
        real_time_qualified=False,power_on_alignment_qualified=False,nested_source_nmi_qualified=False,physical_irq_qualified=False,
        complete_gameplay=False,audio_output=False,rollback=False)
    hashes(bindings.copy())
    write_if_changed(ROOT/'data/tests/timed-tail-summary.json',json.dumps(summary,indent=2)+'\n')
    print('PASS: resident source timing and continuous scanout;',len(results),'cases;',len(fields),'fields; speed remains unqualified')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');main(p.parse_args())
