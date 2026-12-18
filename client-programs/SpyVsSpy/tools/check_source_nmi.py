#!/usr/bin/env python3
"""Original NMI versus direct native AVR with its own source time and bus stamps.

Only initial source/device/video state and entry time are native inputs. The
bus feed and elapsed NMI duration are OUTPUTS checked against original execution.
PPU phase, CPU NMI recognition, live raster deadlines and gameplay remain open.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import shlex
import struct
import subprocess
import sys
from apu_live import Primary,compile_reference
from check_fat import build,write_memory
from check_audio_bus import read_regions,write_regions
from generate_banked_devices import generate as devices
from generate_source_nmi import generate
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed
import check_nmi


class Bus(check_nmi.Bus):
    def boundary(self):return True
    def __setitem__(self,address,value):
        if isinstance(address,int) and address in (0x2006,0x2007):self.event(1,address,value)
        super().__setitem__(address,value)


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def prepare(args,d,MPU):
    source=generate(MPU);dispatch=devices()
    sources=('src/source_data.S','src/state_cache.S','src/storage_spi.S','src/storage_fat.S','src/storage_load.S',
        'src/apu_model.S','src/apu_bus.S','src/banked_dma.S',str(dispatch.relative_to(ROOT)),
        'src/source_clock.S','src/timed_nmi_io.S','src/timed_ppu_bus.S','src/ppu_tick.S',str(source.relative_to(ROOT)),
        'tests/source_nmi_fixture.S',str(Path(args.kernel).resolve()/'spiram.s'))
    flags=('-DSPY_BANKED_STATE=1','-I../src','-I../tests','-Wl,-Tdata=0x800900,--wrap=spy_source_io_time',
        '-Wl,--undefined=spy_timed_nmi_apply_8066')
    deps=set()
    for s in sources:
        path=(ROOT/s).resolve();deps.add(path)
        raw=subprocess.check_output([args.avr_prefix+'gcc','-mmcu=atmega644','-DSPY_BANKED_STATE=1','-DSPY_SD_CONTEXT=spy_sd_context',
            '-DSPY_SD_BUFFER=spy_sd_buffer','-I../src','-I../tests','-x','assembler-with-cpp','-M',str(path)],cwd=ROOT/'default',text=True)
        for p in shlex.split(raw.split(':',1)[1].replace('\\\n',' ')):deps.add((ROOT/'default'/p).resolve())
    for p in list(deps):
        if p.suffix in ('.S','.s'):
            for name in re.findall(r'\.incbin\s+"([^"]+)"',p.read_text()):deps.add((ROOT/'default'/name).resolve())
    for name in ('tools/check_source_nmi.py','tools/generate_source_nmi.py','tools/generate_banked_devices.py','tools/disassemble.py',
        'tools/check_nmi.py','tools/check_ppu.py','tools/check_audio_bus.py','tools/check_fat.py','tools/apu_live.py',
        'tools/emulator.py','tools/mainloop_oracle.py','tools/rom.py','tools/prepare_apu_reference.py',
        'tests/apu_bus_live.cpp','data/SpyVsSpy.dat','data/storage.inc','gameinfo.properties',
        'src/source_devices.S','data/reference-apu/sources.json',
        'data/reference-scheduler/video.bin','data/reference-scheduler/report.json',
        'data/native/source-nmi/manifest.json','data/native/banked-devices/dispatch.json'):
        deps.add(ROOT/name)
    for folder in ('tests/apu_reference','data/reference-apu/sources'):
        deps.update(p for p in (ROOT/folder).rglob('*') if p.is_file())
    deps.update((source_rom(),Path(sys.modules[MPU.__module__].__file__).resolve()))
    inputs={str(p):h(p) for p in sorted(deps)}
    signature=dict(sources=list(sources),flags=list(flags),avr_prefix=args.avr_prefix,packrom_sha256=h(args.packrom))
    manifest=d/'fixture.json';elf=d/'source-nmi.elf';valid=False
    if manifest.exists():
        old=json.loads(manifest.read_text());valid=(old['inputs']==inputs and old['signature']==signature and
            all((d/p).exists() and h(d/p)==digest for p,digest in old['images'].items()))
    if not valid:
        assert not list((d/'parts').glob('*.json')),'Changed native inputs after checkpoints; use a new fixture directory'
        elf,_=build(args,'source-nmi',sources,flags);ref=compile_reference(d)
        images={p.name:h(p) for p in (elf,elf.with_suffix('.hex'),elf.with_suffix('.uze'),ref)}
        write_if_changed(manifest,json.dumps(dict(inputs=inputs,signature=signature,images=images),indent=2)+'\n')
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return elf,symbols,d/'reference-live'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    d=ROOT/'data/tests/source-nmi';d.mkdir(parents=True,exist_ok=True);rom=Rom.read(source_rom())
    elf,symbols,ref=prepare(args,d,MPU);binding=h(d/'fixture.json');a=lambda n:symbols[n]&65535
    if args.resume:
        for p in (d/'parts').glob(f'{args.start:04d}-*.json'):
            cached=json.loads(p.read_text())
            if cached['passed'] and cached['range_start']==args.start and (cached['range_end']==args.stop if args.stop is not None else cached['reference_exhausted']) and cached['fixture_manifest_sha256']==binding and cached['emulator_sha256']==h(args.emulator):
                assert all(h(ROOT/f)==digest for f,digest in cached['feeds'].items());print('PASS: reused native-timed NMI batch',p.stem,flush=True);return
    results=[];states=bytearray();buses=bytearray();replays=0;abi=False;end=args.start;native_cycles=[]
    check_nmi.Bus=Bus
    with Primary(ref) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0')
        assert a('spy_oam')==0xd1c and a('spy_line_admission')==0xe34 and a('__bss_end')<0xd1c
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();assert emu.memory('SPIRAM',0,len(payload))==payload
        guards=[]
        for lo,hi in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x1b000)):
            raw=bytes((i*73+(i>>9)+31)&255 for i in range(lo,hi));write_memory(emu,'SPIRAM',lo,raw);guards.append((lo,raw))
        internal=[]
        for lo,hi in ((a('__bss_end'),0xd1c),(0xe1c,0xe34),(0xed4,0x1000)):
            raw=bytes((i*29+53)&255 for i in range(lo,hi));write_memory(emu,'SRAM',lo,raw);internal.append((lo,raw))
        for index,row in enumerate(check_nmi.scenarios(MPU,rom,primary)):
            if args.stop is not None and index>=args.stop:break
            if index<args.start:continue
            start=(row['end']-row['source_cycles'])&0xffffffff
            feed=b''.join(row['feed'][i:i+8]+struct.pack('<H',row['source_io_pcs'][i//8]) for i in range(0,len(row['feed']),8));assert len(feed)<=0x5000
            def setup():
                stop('call_run')
                write_regions(emu,[('SPIRAM',0x10000,row['before']),('SPIRAM',0x15000,row['video']),
                    ('SRAM',a('spy_device_context'),row['device']),('SRAM',a('spy_source_clock_context'),struct.pack('<IIBBH',start,0,0,0,0)),
                    ('SRAM',a('spy_timed_nmi_context'),bytes(5)),('SRAM',a('spy_timed_ppu_high'),bytes(13)),
                    ('SRAM',a('call_target'),struct.pack('<H',symbols['spy_timed_nmi_apply_8066']//2)+bytes(7))])
                stop('spy_state_load');emu.command('STEP_OUT');emu.wait()
                for lo,hi in ((0,256),(0x400,0x480),(0x7a0,0x7c0)):
                    write_memory(emu,'SPIRAM',0x10000+lo,bytes(x^0xa7 for x in row['before'][lo:hi]))
            setup()
            if index==args.start:
                stop('spy_timed_nmi_apply_8066');before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],('ABI',r)
                assert after['regs'][1]==0;abi=True;native_cycles.append(after['cycle']-before['cycle'])
            def observe():
                stop('call_done')
                vals,regs=read_regions(emu,[('SRAM',a('call_status'),1),('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),
                    ('SRAM',a('spy_device_context'),60),('SRAM',a('spy_source_clock_context'),12),('SRAM',a('spy_timed_nmi_context'),5),
                    ('SRAM',a('snmi_count'),2),('SPIRAM',0x1b000,len(feed))])
                assert vals[0]==b'\0',(index,row['name'],'status',vals[0])
                assert vals[7]==feed,(index,row['name'],'bus timestamps/PC/data',[(i,x,y) for i,(x,y) in enumerate(zip(vals[7],feed)) if x!=y][:20])
                wanted=row['after'];assert vals[1][:0x160]+vals[1][0x200:]==wanted[:0x160]+wanted[0x200:],(index,row['name'],'RAM',[(hex(i),x,y) for i,(x,y) in enumerate(zip(vals[1],wanted)) if x!=y and not 0x160<=i<0x200][:16])
                assert vals[2]==row['video_after'],(index,row['name'],'video',[(i,x,y) for i,(x,y) in enumerate(zip(vals[2],row['video_after'])) if x!=y][:16])
                assert vals[3]==row['device_after'],(index,row['name'],'device/APU',[(i,x,y) for i,(x,y) in enumerate(zip(vals[3],row['device_after'])) if x!=y][:16])
                assert vals[4]==struct.pack('<IIBBH',row['end'],0,0,0,0),(index,row['name'],'source duration',vals[4].hex(),row['end'])
                assert vals[5][:3]==bytes(3) and int.from_bytes(vals[6],'little')==len(feed)//10 and regs['regs'][1]==0
                return vals[1][:0x160]+vals[1][0x200:]+b''.join(vals[2:6])
            observed=observe()
            if index%127==0:setup();assert observe()==observed;replays+=1
            states.extend(observed);buses.extend(feed);end=index+1
            results.append({k:row[k] for k in ('name','source_cycles','source_instructions','source_io_pcs','dma_stall')})
            if index%50==0:print(f'PASS: native timed NMI {index+1} {row["name"]}, {len(feed)//10} independently timed bus accesses',flush=True)
        assert results and (args.stop is None or end==args.stop)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for lo,raw in guards:assert emu.memory('SPIRAM',lo,len(raw))==raw,('SPI guard',hex(lo))
        for lo,raw in internal:
            v=emu.memory('SRAM',lo,len(raw));assert v==raw,('SRAM guard',hex(lo),[hex(lo+i) for i,(x,y) in enumerate(zip(v,raw)) if x!=y][:12])
    manifest=json.loads((d/'fixture.json').read_text());assert all(h(p)==digest for p,digest in manifest['inputs'].items())
    assert all(h(d/p)==digest for p,digest in manifest['images'].items())
    stem=f'{args.start:04d}-{end:04d}';feeds={}
    for name,raw in (('states',states),('bus',buses)):
        p=d/'parts'/(stem+'-'+name+'.bin');write_if_changed(p,raw);feeds[str(p.relative_to(ROOT))]=h(p)
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,range_start=args.start,range_end=end,reference_exhausted=args.stop is None,
        calls=len(results),fixture_manifest_sha256=binding,fixture_elf_sha256=h(elf),emulator_sha256=h(args.emulator),feeds=feeds,
        native_abi_checked=abi,snapshot_replays=replays,results=results,memory_guards_checked=True,source_hashes_checked=True,
        native_timestamps_computed=True,native_elapsed_duration_computed=True,input_timing_feed=False,input_device_read_results=False,
        measured_native_call_cycles=native_cycles,source_phase_qualified=False,live_gameplay_integrated=False)
    write_if_changed(d/'parts'/(stem+'.json'),json.dumps(report,indent=2)+'\n');print('PASS: native timed NMI guarded range',stem,flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--start',type=int,default=0);p.add_argument('--stop',type=int);p.add_argument('--resume',action='store_true');main(p.parse_args())
