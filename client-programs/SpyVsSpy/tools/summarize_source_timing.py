#!/usr/bin/env python3
"""Bind source-clock checks and complete instruction-boundary OAM/NMI coverage.

This qualifies explicit source instruction work and interrupted publication.
The NMI bus/duration inputs remain supplied by the original oracle; no PPU
phase, complete work clock, production gameplay or raster deadline is proven.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from rom import ROOT,Rom,source_rom,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    from check_timed_oam import cases,plain_trace
    d=ROOT/'data/tests/timed-oam';manifest_path=d/'fixture.json';manifest=json.loads(manifest_path.read_text())
    for p,digest in manifest['inputs'].items():assert h(p)==digest,p
    for p,digest in manifest['images'].items():assert h(d/p)==digest,p
    rom=Rom.read(source_rom());rows=cases(MPU,rom)
    paths=sorted((d/'parts').glob('*.json'));assert paths
    position=0;results=[];bindings={str(manifest_path.relative_to(ROOT)):h(manifest_path)};abi=set();replays=0
    state_hash=sha256();trace_hash=sha256();stalls=set()
    nominal={entry:plain_trace(MPU,rom,entry) for entry in (0x9085,0x909a)}
    for p in paths:
        r=json.loads(p.read_text());assert r['passed'] and r['memory_guards_checked'] and r['source_hashes_checked']
        assert r['range_start']==position and position<r['range_end']<=len(rows) and r['total_cases']==len(rows)
        assert r['fixture_manifest_sha256']==h(manifest_path) and r['fixture_elf_sha256']==h(d/'timed-oam.elf')
        assert r['emulator_sha256']==h(args.emulator) and r['rom_sha256']==rom.digest
        assert len(r['results'])==r['range_end']-position
        for f,digest in r['feeds'].items():assert h(ROOT/f)==digest,f
        state_file=next(f for f in r['feeds'] if f.endswith('-states.bin'))
        work_file=next(f for f in r['feeds'] if f.endswith('-work.bin'))
        states=(ROOT/state_file).read_bytes();work=(ROOT/work_file).read_bytes()
        assert len(states)==4301*len(r['results'])
        cursor=0
        for offset,result in enumerate(r['results']):
            index=position+offset;entry,cut=rows[index];assert result['index']==index and result['entry']==entry
            assert result['cut_pc']==(cut[0] if cut else None) and result['cut_source_clocks']==(cut[3] if cut else None)
            source=nominal[entry];assert result['instructions']==len(source)
            size=len(source)*4;raw=work[cursor:cursor+size];cursor+=size
            assert sha256(raw).hexdigest()==result['trace_sha256']
            trace=list(struct.iter_unpack('<HBB',raw))
            assert [(pc,cycles) for pc,cycles,_ in trace]==[(pc,cycles) for pc,cycles,_,_ in source]
            assert sum(t[1] for t in trace)==result['source_work_clocks']==source[-1][3]
            assert sha256(states[offset*4301:(offset+1)*4301]).hexdigest()==result['state_sha256']
            if cut:assert result['nmi_source_clocks']>0;stalls.add(result['nmi_dma_stall'])
            else:assert result['nmi_source_clocks']==0
        assert cursor==len(work)
        state_hash.update(states);trace_hash.update(work);results.extend(r['results']);position=r['range_end']
        abi.update(r['abi_checked']);replays+=r['snapshot_replays'];bindings[str(p.relative_to(ROOT))]=h(p)
        bindings.update(r['feeds'])
    assert position==len(rows)==1818 and stalls=={513,514}
    full_cuts=[r for r in results if r['entry']==0x9085 and r['cut_pc'] is not None]
    assert len(full_cuts)==len(nominal[0x9085])==1798
    assert abi=={'spy_timed_oam_publish_9085','spy_timed_oam_copy_909a'}
    clock_path=ROOT/'data/tests/source-clock/report.json';clock=json.loads(clock_path.read_text())
    assert clock['passed'] and clock['cases']==3403 and clock['snapshot_replays']==64
    for p,digest in clock['sources'].items():assert h(ROOT/p)==digest,p
    assert clock['emulator_sha256']==h(args.emulator)
    assert clock['fixture_elf_sha256']==h(ROOT/'data/tests/source-clock/source-clock.elf')
    bindings[str(clock_path.relative_to(ROOT))]=h(clock_path)
    metadata_path=ROOT/'data/source-timing/oam.json';metadata=json.loads(metadata_path.read_text())
    assert metadata['passed'] and metadata['rom_sha256']==rom.digest
    assert metadata['native_source_sha256']==h(ROOT/'src/timed_oam.S')
    assert metadata['tool_sha256']==h(ROOT/'tools/extract_source_timing.py')
    assert metadata['decode_tool_sha256']==h(ROOT/'tools/disassemble.py')
    assert metadata['timing_table_sha256']==h(sys.modules[MPU.__module__].__file__)
    source=rom.prg[0x1085:0x10a8];assert (ROOT/'data/source-timing/oam-code.bin').read_bytes()==source
    assert metadata['source_bytes_sha256']==sha256(source).hexdigest() and metadata['bytes']==35
    assert len(metadata['instructions'])==19
    for p in (metadata_path,ROOT/'data/source-timing/oam-code.bin',ROOT/'default/Makefile.source-timing'):
        bindings[str(p.relative_to(ROOT))]=h(p)
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,bindings=bindings,
        clock_cases=clock['cases'],clock_context_bytes=12,oam_cases=position,publication_interrupt_boundaries=1798,
        publication_source_clocks=5399,copy_source_clocks=4103,snapshot_replays=replays+clock['snapshot_replays'],
        original_nmi_inside_native_work=True,nmi_dma_stalls=sorted(stalls),abi_checked=sorted(abi),
        state_feed_sha256=state_hash.hexdigest(),work_feed_sha256=trace_hash.hexdigest(),
        nmi_bus_timestamps_are_oracle_inputs=True,nmi_elapsed_cycles_are_oracle_inputs=True,
        source_frame_phase_qualified=False,whole_game_work_covered=False,live_gameplay_integrated=False,
        complete_stack_bound_qualified=False,physical_irq_qualified=False,
        normal_uze_sha256=h(ROOT/'default/SpyVsSpy.uze'),normal_package_changed=False)
    assert report['normal_uze_sha256']=='dd4350fff70959c0a9924713803a67957da06f963c0859904f951c78f6687d3a'
    write_if_changed(ROOT/'data/tests/source-timing-summary.json',json.dumps(report,indent=2)+'\n')
    print('PASS: native source clock and every original OAM publication instruction boundary, with native NMI/device effects',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');main(p.parse_args())
