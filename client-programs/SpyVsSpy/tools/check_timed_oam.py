#!/usr/bin/env python3
"""Compare timed native OAM work interrupted by the real translated NMI body.

Each eligible interrupt boundary is supplied explicitly. The NMI's source bus
timestamps and total duration remain original-oracle inputs. PPU edge/CPU NMI
recognition, other routine work, live raster pacing and gameplay are unfinished.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import re
import struct
import sys
import subprocess
from apu_live import Primary,compile_reference
from check_audio import SOURCES as AUDIO_SOURCES
from check_audio_bus import read_regions,write_regions
from check_fat import build,write_memory
from check_nmi import original as original_nmi
from check_ppu import cases as video_cases
from generate_banked_devices import generate
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def plain_trace(MPU,rom,entry):
    bus=list(bytes(0x8000)+rom.prg);cpu=MPU(memory=bus,pc=entry)
    cpu.sp=0xfd;bus[0x1fe:0x200]=[255,0x6f];cpu.a=0xa5
    trace=[]
    while cpu.pc!=0x7000:
        pc,old=cpu.pc,cpu.processorCycles;cpu.step();trace.append((pc,cpu.processorCycles-old,cpu.a,cpu.processorCycles))
    return trace


def cases(MPU,rom):
    full=plain_trace(MPU,rom,0x9085);copy=plain_trace(MPU,rom,0x909a)
    assert full[-1][3]==5399 and copy[-1][3]==4103
    rows=[(0x9085,None),(0x909a,None)]
    rows.extend((0x9085,t) for t in full)
    # Separate callable copy entry, with its own source A/stack contract.
    rows.extend((0x909a,copy[i]) for i in sorted({0,1,2,len(copy)-2,len(copy)-1,*range(0,len(copy),97)}))
    return rows


def original(MPU,rom,primary,index,entry,cut):
    rng=random.Random(0x909a0000+index);template=video_cases()[index%len(video_cases())][1]
    state=bytearray(template);state[0]=0x88;state[1]=0x1e;state[0xe2]=1;state[0xd3]=0
    state[0x200:0x400]=rng.randbytes(512);state[0x7b]=rng.randrange(256)
    before=bytes(state);video=rng.randbytes(2048)+bytes(rng.randrange(64) for _ in range(32))+bytes([0x1e,0,0,0])+rng.randbytes(256)
    primary.reset();start=0xfffff800 if index%7==0 else index&1
    primary.sync(start) if start<65536 else None
    if start>=65536:
        # APU clock is explicitly seeded near wrap, without a multi-billion
        # cycle warm-up. Counter state stays reset; the clock word is canonical.
        initial_device=bytes(8)+primary.state()[:-4]+struct.pack('<I',start)
        primary.time=start
    else:initial_device=bytes(8)+primary.state()
    device=initial_device;picture=video
    cpu=MPU(memory=list(bytes(0x8000)+rom.prg),pc=entry);bus=cpu.memory;bus[:2048]=state
    cpu.a=(index*29+0xa5)&255;source_a=cpu.a;cpu.x=0x73;cpu.y=0x59;cpu.p=0x20;cpu.sp=0xfd
    bus[0x1fe:0x200]=[255,0x6f]
    trace=bytearray();nmi=None;fired=False;event_time=None
    while cpu.pc!=0x7000:
        pc,old=cpu.pc,cpu.processorCycles;cpu.step();delta=cpu.processorCycles-old
        trace.extend(struct.pack('<HBB',pc,delta,cpu.a))
        if cut and not fired and cpu.processorCycles>=cut[3]:
            event_time=(start+cpu.processorCycles)&0xffffffff
            nmi=original_nmi(MPU,rom,primary,f'oam-cut-{index}',bytes(bus[:2048]),picture,device,event_time,index)
            # The reference NMI uses an isolated host CPU; preserve this
            # call's real 6502 stack/return addresses when applying effects.
            bus[:0x160]=nmi['after'][:0x160];bus[0x200:2048]=nmi['after'][0x200:]
            picture=nmi['video_after'];device=nmi['device_after']
            cpu.processorCycles+=nmi['source_cycles'];fired=True
    now=(start+cpu.processorCycles)&0xffffffff
    return dict(before=before,video=video,device=initial_device,after=bytes(bus[:2048]),video_after=picture,device_after=device,
        trace=bytes(trace),end=now,start=start,source_a=source_a,nmi=nmi,event_time=event_time,
        deadline=(start+cut[3])&0xffffffff if cut else 0,last_pc=pc)


def fixture(args,d,MPU):
    # Isolate includes from the resident NMI fixture's sibling menu copy.
    # The canonical menu fixture owns the banked $D1C/$E34 working set.
    base=d/'nmi_base_fixture.S';write_if_changed(base,(ROOT/'tests/ending_fixture.S').read_text())
    generated_nmi=d/'timed_nmi_fixture.S'
    write_if_changed(generated_nmi,(ROOT/'tests/nmi_fixture.S').read_text().replace('../data/tests/nmi/nmi_base_fixture.S',str(base)))
    dispatch=generate();sources=('src/nmi_banked.S',str(dispatch.relative_to(ROOT)),'src/banked_dma.S','src/banked_ppu.S',
        'src/apu_bus.S','src/apu_model.S',*(p for p in AUDIO_SOURCES if p!='tests/audio_fixture.S'),
        'src/source_clock.S','src/source_work.S','src/timed_oam.S','tests/timed_oam_fixture.S',str(Path(args.kernel).resolve()/'spiram.s'))
    flags=('-DSPY_BANKED_STATE=1','-DSPY_WRAP_GFX=1','-I'+str(d),'-I../src','-I../tests',
        '-Wl,-Tdata=0x800900,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8,--wrap=spy_work_instruction',
        '-Wl,'+','.join('--undefined='+s for s in ('test_timed_oam_call','test_timed_nmi_interrupt','spy_timed_oam_publish_9085','spy_timed_oam_copy_909a','spy_nmi_apply_8066','spy_nmi_interrupt_8066')))
    dependencies={ROOT/p for p in sources}
    dependencies.update((ROOT/'src').glob('*.h'));dependencies.update((ROOT/'src').glob('*.S'))
    dependencies.update((ROOT/'tests').glob('*fixture.S'))
    dependencies.update((ROOT/'tests/apu_reference').rglob('*'));dependencies={p for p in dependencies if p.is_file()}
    for p in list(dependencies):
        if p.suffix=='.S':
            for value in re.findall(r'\.incbin\s+"([^"]+)"',p.read_text()):dependencies.add((ROOT/'default'/value).resolve())
    for name in ('tools/check_timed_oam.py','tools/check_nmi.py','tools/check_audio_bus.py','tools/check_ppu.py','tools/check_graphics.py',
        'tools/apu_live.py','tools/check_fat.py','tools/emulator.py','tools/mainloop_oracle.py','tools/rom.py','tools/generate_banked_devices.py',
        'tests/nmi_fixture.S','tests/apu_bus_live.cpp','tools/prepare_apu_reference.py',
        'data/SpyVsSpy.dat','data/storage.inc','data/reference-apu/sources.json'):
        dependencies.add(ROOT/name)
    dependencies.update((base,generated_nmi))
    dependencies.add(source_rom());dependencies.add(Path(sys.modules[MPU.__module__].__file__).resolve())
    dependencies.update((ROOT/'data/reference-apu/sources').glob('*'))
    inputs={str(p.resolve()):h(p) for p in sorted(dependencies) if p.is_file()}
    signature=dict(flags=list(flags),sources=list(sources),avr_prefix=args.avr_prefix,packrom_sha256=h(args.packrom))
    manifest=d/'fixture.json';elf=d/'timed-oam.elf';valid=False
    if manifest.exists():
        old=json.loads(manifest.read_text());valid=(old['inputs']==inputs and old['signature']==signature and
            all((d/p).is_file() and h(d/p)==v for p,v in old['images'].items()))
    if not valid:
        assert not list((d/'parts').glob('*.json')),'Inputs changed after saved checkpoints; use a new fixture directory'
        elf,_=build(args,'timed-oam',sources,flags)
        reference=compile_reference(d)
        images={p.name:h(p) for p in (elf,elf.with_suffix('.hex'),elf.with_suffix('.uze'),reference)}
        write_if_changed(manifest,json.dumps(dict(inputs=inputs,signature=signature,images=images),indent=2)+'\n')
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return elf,symbols,d/'reference-live'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());d=ROOT/'data/tests/timed-oam';d.mkdir(parents=True,exist_ok=True)
    elf,symbols,reference=fixture(args,d,MPU);rows=cases(MPU,rom);end=args.stop if args.stop is not None else len(rows)
    assert 0<=args.start<end<=len(rows)
    path=d/'parts'/f'{args.start:04d}-{end:04d}.json';binding=h(d/'fixture.json')
    if args.resume and path.exists():
        cached=json.loads(path.read_text())
        if cached.get('passed') and cached['fixture_manifest_sha256']==binding and cached['emulator_sha256']==h(args.emulator):
            assert all(h(ROOT/p)==v for p,v in cached['feeds'].items())
            print(f'PASS: reused timed OAM range {args.start}..{end-1}',flush=True);return
    a=lambda n:symbols[n]&65535
    states=bytearray();traces=bytearray();results=[];abi=set();replays=0
    with Primary(reference) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0')
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();assert emu.memory('SPIRAM',0,len(payload))==payload
        guards=[]
        for lo,hi in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x1b000),(0x1b200,0x1c000),(0x1e000,0x20000)):
            raw=bytes((i*73+(i>>9)+31)&255 for i in range(lo,hi));write_memory(emu,'SPIRAM',lo,raw);guards.append((lo,raw))
        internal=[];assert a('__bss_end')<0xd1c and a('spy_oam')==0xd1c and a('spy_line_admission')==0xe34
        for lo,hi in ((a('__bss_end'),0xd1c),(0xe1c,0xe34),(0xed4,0x1000)):
            raw=bytes((i*29+53)&255 for i in range(lo,hi));write_memory(emu,'SRAM',lo,raw);internal.append((lo,raw))
        for index in range(args.start,end):
            entry,cut=rows[index];row=original(MPU,rom,primary,index,entry,cut);nmi=row['nmi'];events=len(nmi['feed'])//8 if nmi else 0
            feed=(nmi['feed'] if nmi else b'')+bytes([0x97])*(512-8*events)
            context=struct.pack('<IIBBH',row['start'],row['deadline'],int(cut is not None),0,0)
            nmi_symbol='spy_nmi_interrupt_8066' if index%16==0 else 'spy_nmi_apply_8066'
            nmi_target='test_timed_nmi_interrupt' if index%16==0 else nmi_symbol
            def prepare():
                stop('call_run')
                write_regions(emu,[('SPIRAM',0x10000,row['before']),('SPIRAM',0x15000,row['video']),('SPIRAM',0x1b000,feed),
                    ('SRAM',a('spy_device_context'),row['device']),('SRAM',a('spy_nmi_status'),b'\xff'),
                    ('SRAM',a('nmi_target'),struct.pack('<HI',symbols[nmi_target]//2,nmi['end'] if nmi else row['start'])+bytes([0,events])),
                    ('SRAM',a('spy_source_clock_context'),context),
                    ('SRAM',a('oam_target'),struct.pack('<HBH',symbols['spy_timed_oam_publish_9085' if entry==0x9085 else 'spy_timed_oam_copy_909a']//2,row['source_a'],nmi['source_cycles'] if nmi else 0)+bytes(7)),
                    ('SRAM',a('call_target'),struct.pack('<H',symbols['test_timed_oam_call']//2)+bytes(7))])
            prepare()
            if index==args.start:
                target='spy_timed_oam_publish_9085' if entry==0x9085 else 'spy_timed_oam_copy_909a'
                stop(target);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],('ABI',target,r)
                assert after['regs'][1]==0;abi.add(target)
            def observe():
                stop('call_done')
                vals,regs=read_regions(emu,[('SRAM',a('call_status'),1),('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),
                    ('SRAM',a('spy_device_context'),60),('SRAM',a('spy_source_clock_context'),12),('SRAM',a('oam_events'),1),
                    ('SRAM',a('oam_work_count'),2),('SPIRAM',0x1c000,len(row['trace'])),('SRAM',a('nmi_io_count'),1),('SPIRAM',0x1b000,512)])
                assert vals[0]==b'\0',(index,'status',vals[0])
                expected=row['after'];assert vals[1][:0x160]+vals[1][0x200:]==expected[:0x160]+expected[0x200:],(index,'RAM',[(hex(i),x,y) for i,(x,y) in enumerate(zip(vals[1],expected)) if x!=y and not 0x160<=i<0x200][:12])
                assert vals[2]==row['video_after'],(index,'video/OAM')
                assert vals[3]==row['device_after'],(index,'device/APU')
                expected_clock=struct.pack('<IIBBH',row['end'],row['deadline'],0,0,row['last_pc'])
                assert vals[4]==expected_clock,(index,'clock',vals[4].hex(),expected_clock.hex())
                assert vals[5]==bytes([bool(nmi)]) and int.from_bytes(vals[6],'little')==len(row['trace'])//4
                assert vals[7]==row['trace'],(index,'instruction work feed',[(i,x,y) for i,(x,y) in enumerate(zip(vals[7],row['trace'])) if x!=y][:12])
                assert vals[8]==bytes([events]) and vals[9]==feed and regs['regs'][1]==0
                return b''.join((vals[1][:0x160],vals[1][0x200:],*vals[2:6]))
            observed=observe()
            if index%97==0:
                prepare();assert observe()==observed;replays+=1
            states.extend(observed);traces.extend(row['trace'])
            results.append(dict(index=index,entry=entry,cut_pc=cut[0] if cut else None,cut_source_clocks=cut[3] if cut else None,
                source_work_clocks=5399 if entry==0x9085 else 4103,instructions=len(row['trace'])//4,
                nmi_source_clocks=nmi['source_cycles'] if nmi else 0,nmi_dma_stall=nmi['dma_stall'] if nmi else 0,
                nmi_entry=nmi_symbol if nmi else None,state_sha256=sha256(observed).hexdigest(),trace_sha256=sha256(row['trace']).hexdigest()))
            if index%25==0:print(f'PASS: timed OAM {index+1}/{len(rows)}, source boundary {hex(cut[0]) if cut else "none"}',flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for lo,raw in guards:assert emu.memory('SPIRAM',lo,len(raw))==raw,('SPI guard',hex(lo))
        for lo,raw in internal:
            actual=emu.memory('SRAM',lo,len(raw))
            assert actual==raw,('SRAM guard',hex(lo),[(hex(lo+i),x,y) for i,(x,y) in enumerate(zip(actual,raw)) if x!=y][:20],
                'last',[hex(lo+i) for i,(x,y) in enumerate(zip(actual,raw)) if x!=y][-5:],emu.command('READ_REGS'))
    manifest=json.loads((d/'fixture.json').read_text())
    assert all(h(p)==digest for p,digest in manifest['inputs'].items())
    assert all(h(d/p)==digest for p,digest in manifest['images'].items())
    feeds={}
    for label,raw in (('states',states),('work',traces)):
        p=path.with_name(path.stem+'-'+label+'.bin');write_if_changed(p,raw);feeds[str(p.relative_to(ROOT))]=h(p)
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,range_start=args.start,range_end=end,total_cases=len(rows),
        fixture_manifest_sha256=binding,emulator_sha256=h(args.emulator),fixture_elf_sha256=h(elf),feeds=feeds,
        memory_guards_checked=True,source_hashes_checked=True,snapshot_replays=replays,abi_checked=sorted(abi),results=results,
        source_frame_phase_qualified=False,whole_game_work_covered=False,live_gameplay_integrated=False,physical_irq_qualified=False)
    write_if_changed(path,json.dumps(report,indent=2)+'\n');print(f'PASS: guarded timed OAM range {args.start}..{end-1}',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--start',type=int,default=0);p.add_argument('--stop',type=int);p.add_argument('--resume',action='store_true');main(p.parse_args())
