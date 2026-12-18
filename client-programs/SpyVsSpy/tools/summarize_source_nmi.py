#!/usr/bin/env python3
"""Bind native-computed NMI work/bus timing and continuous work integration.

Native inputs contain no timing feed or NMI elapsed duration. Eligible entry
and initial device state are explicit. PPU/CPU recognition, other game work,
physical raster timing and playable gameplay remain unfinished.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from disassemble import decode
from rom import ROOT,Rom,source_rom,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    d=ROOT/'data/tests/source-nmi';mp=d/'fixture.json';m=json.loads(mp.read_text());rom=Rom.read(source_rom())
    for p,digest in m['inputs'].items():assert h(p)==digest,p
    for p,digest in m['images'].items():assert h(d/p)==digest,p
    meta_path=ROOT/'data/native/source-nmi/manifest.json';meta=json.loads(meta_path.read_text())
    assert meta['rom_sha256']==rom.digest and meta['tool_sha256']==h(ROOT/'tools/generate_source_nmi.py')
    assert meta['decoder_sha256']==h(ROOT/'tools/disassemble.py') and meta['timing_table_sha256']==h(sys.modules[MPU.__module__].__file__)
    assert meta['output_sha256']==h(meta_path.parent/'nmi.S') and not meta['indirect_dispatch'] and not meta['source_opcode_fetch']
    assert len(meta['source_instructions'])==740 and sum(len(bytes.fromhex(x['bytes'])) for x in meta['source_instructions'])==1564
    for row in meta['source_instructions']:
        name,mode,raw,operand,target=decode(rom.prg,row['pc'])
        assert raw.hex()==row['bytes'] and name==row['mnemonic'] and mode==row['mode']
        assert MPU.cycletime[raw[0]]==row['base_cycles']
    baseline_path=ROOT/'data/tests/nmi-banked-small/report.json';baseline=json.loads(baseline_path.read_text())
    assert baseline['passed'] and baseline['calls']==3914 and baseline['rom_sha256']==rom.digest
    bindings={str(mp.relative_to(ROOT)):h(mp),str(meta_path.relative_to(ROOT)):h(meta_path),str(baseline_path.relative_to(ROOT)):h(baseline_path)}
    position=0;results=[];state_hash=sha256();bus_hash=sha256();events=0;replays=0;stalls=set();native_cycles=[]
    paths=sorted((d/'parts').glob('*.json'));assert paths
    for p in paths:
        r=json.loads(p.read_text());assert r['passed'] and r['range_start']==position and r['range_end']>position
        assert r['reference_exhausted']==(p==paths[-1])
        assert r['memory_guards_checked'] and r['source_hashes_checked'] and r['native_abi_checked']
        assert r['native_timestamps_computed'] and r['native_elapsed_duration_computed']
        assert not r['input_timing_feed'] and not r['input_device_read_results']
        assert r['fixture_manifest_sha256']==h(mp) and r['fixture_elf_sha256']==h(d/'source-nmi.elf')
        assert r['emulator_sha256']==h(args.emulator) and r['rom_sha256']==rom.digest
        assert r['calls']==r['range_end']-position==len(r['results'])
        for f,digest in r['feeds'].items():assert h(ROOT/f)==digest,f
        state_file=next(f for f in r['feeds'] if f.endswith('-states.bin'));bus_file=next(f for f in r['feeds'] if f.endswith('-bus.bin'))
        states=(ROOT/state_file).read_bytes();bus=(ROOT/bus_file).read_bytes();assert len(states)==4305*r['calls']
        cursor=0
        for offset,row in enumerate(r['results']):
            old=baseline['results'][position+offset]
            for k in ('name','source_cycles','source_instructions','dma_stall'):assert row[k]==old[k],(position+offset,k)
            count=len(row['source_io_pcs']);raw=bus[cursor:cursor+count*10];cursor+=count*10
            records=list(struct.iter_unpack('<IBHBH',raw));assert [rec[4] for rec in records]==row['source_io_pcs']
            assert records[0][4]==0x806b and records[-1][4]==0x80a1
            prior=[pc for t,k,addr,v,pc in records if addr>=0x4000 or 0x8066<=pc<=0x80a5 or 0x92fe<=pc<=0x930b]
            assert prior==old['source_io_pcs'],(row['name'],'preceding oracle bus scope')
            chunk=states[offset*4305:(offset+1)*4305];end=int.from_bytes(chunk[4288:4292],'little')
            start=(records[0][0]-19)&0xffffffff
            assert (end-start)&0xffffffff==row['source_cycles']
            assert chunk[4300:4303]==bytes(3) and int.from_bytes(chunk[4303:4305],'little')==records[-1][4]
            dma=[t for t,k,addr,v,pc in records if k==1 and addr==0x4014];assert len(dma)==1
            assert row['dma_stall']==513+int(not(dma[0]&1));stalls.add(row['dma_stall'])
            assert all(((b[0]-a[0])&0xffffffff)<=65535 for a,b in zip(records,records[1:]))
            events+=count
        assert cursor==len(bus)
        state_hash.update(states);bus_hash.update(bus);results.extend(r['results']);position=r['range_end']
        replays+=r['snapshot_replays'];native_cycles.extend(r['measured_native_call_cycles'])
        bindings[str(p.relative_to(ROOT))]=h(p);bindings.update(r['feeds'])
    assert position==3914 and stalls=={513,514}
    edge_path=d/'edges/report.json';edge=json.loads(edge_path.read_text())
    assert edge['passed'] and edge['cases']==64 and edge['tool_sha256']==h(ROOT/'tools/check_source_nmi_edges.py')
    assert edge['fixture_manifest_sha256']==h(mp) and edge['emulator_sha256']==h(args.emulator) and not edge['input_timing_feed']
    assert edge['abi_checked']==['future-apu-clock','recovery','reentry','wrap']
    live_path=ROOT/'data/tests/source-work-live/report.json';live=json.loads(live_path.read_text())
    assert live['passed'] and live['cases']==51 and live['snapshot_replays']==8 and live['production_event_binding_selected']
    assert live['tool_sha256']==h(ROOT/'tools/check_source_work_live.py') and live['parent_fixture_manifest_sha256']==h(mp)
    assert live['emulator_sha256']==h(args.emulator) and not live['input_bus_timing_feed'] and not live['input_nmi_duration']
    assert live['fixture_elf_sha256']==h(live_path.parent/'source-work-live.elf')
    for p,digest in live['sources'].items():assert h(p)==digest,p
    for p in (edge_path,live_path):bindings[str(p.relative_to(ROOT))]=h(p)
    for p in (ROOT/'default/Makefile.source-nmi',ROOT/'data/native/source-nmi/nmi.S'):
        bindings[str(p.relative_to(ROOT))]=h(p)
    normal_sha=h(ROOT/'default/SpyVsSpy.uze');assert normal_sha=='dd4350fff70959c0a9924713803a67957da06f963c0859904f951c78f6687d3a'
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,bindings=bindings,
        compiled_source_instructions=740,compiled_source_bytes=1564,nmi_cases=position,bus_accesses=events,
        source_cpu_cycles=dict(min=min(x['source_cycles'] for x in results),max=max(x['source_cycles'] for x in results)),
        sampled_native_call_cycles=dict(min=min(native_cycles),max=max(native_cycles)),
        snapshots_replayed=replays+live['snapshot_replays'],edge_cases=64,continuous_work_cases=51,
        native_nmi_timestamps_computed=True,native_nmi_elapsed_duration_computed=True,input_timing_feed=False,
        input_nmi_duration=False,source_phase_qualified=False,whole_game_work_covered=False,
        live_gameplay_integrated=False,physical_irq_qualified=False,complete_stack_bound_qualified=False,
        normal_uze_sha256=normal_sha,normal_package_changed=False)
    write_if_changed(ROOT/'data/tests/source-nmi-summary.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {position} native-timed NMIs, {events} independently stamped bus accesses, continuous source work and error/rollover checks',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');main(p.parse_args())
