#!/usr/bin/env python3
"""Check native timed work and production NMI binding in continuous execution.

Only eligible interrupt deadlines are supplied. The native event/handler compute
all NMI timestamps, DMA stalls and elapsed duration. Source PPU phase, the rest
of the game work clock, active raster and playable integration remain unfinished.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import subprocess
import sys
from apu_live import Primary
from check_audio_bus import read_regions,write_regions
from check_fat import build,write_memory
from check_ppu import cases as video_cases
from check_source_nmi import Bus
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed
import check_nmi


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def original(MPU,rom,primary,index,entry,deadline):
    rng=random.Random(0x8066ea82+index);state=bytearray(video_cases()[index%len(video_cases())][1])
    state[0]=0x88;state[1]=0x1e;state[0xe2]=1;state[0xd3]=0;state[0x200:0x400]=rng.randbytes(512)
    primary.reset();start=0xfffffff0 if index%5==0 else index&1
    device=bytes(8)+primary.state()[:-4]+struct.pack('<I',start);primary.time=start
    video=rng.randbytes(2048)+bytes(x&63 for x in rng.randbytes(32))+bytes([0x1e,0,0,0])+rng.randbytes(256)
    before=bytes(state);bus=list(state+bytes(0x8000-2048)+rom.prg);cpu=MPU(memory=bus,pc=entry)
    source_a=1 if entry==0xea82 else (index*29+0xa5)&255;cpu.a=source_a;cpu.p=0x20;cpu.sp=0xfd;bus[0x1fe:0x200]=[255,0x6f]
    picture=video;dev=device;nmi=None;steps=0
    while cpu.pc!=0x7000:
        pc=cpu.pc;cpu.step();steps+=1;assert steps<100000
        if nmi is None and cpu.processorCycles>=deadline:
            nmi=check_nmi.original(MPU,rom,primary,f'live-work-{index}',bytes(bus[:2048]),picture,dev,(start+cpu.processorCycles)&0xffffffff,index)
            bus[:0x160]=nmi['after'][:0x160];bus[0x200:2048]=nmi['after'][0x200:]
            picture=nmi['video_after'];dev=nmi['device_after'];cpu.processorCycles+=nmi['source_cycles']
    assert nmi is not None
    feed=b''.join(nmi['feed'][i:i+8]+struct.pack('<H',nmi['source_io_pcs'][i//8]) for i in range(0,len(nmi['feed']),8))
    return dict(before=before,video=video,device=device,after=bytes(bus[:2048]),video_after=picture,device_after=dev,
        start=start,end=(start+cpu.processorCycles)&0xffffffff,feed=feed,nmi_cycles=nmi['source_cycles'],source_a=source_a,last_pc=pc,steps=steps)


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    parent=ROOT/'data/tests/source-nmi';base=json.loads((parent/'fixture.json').read_text())
    assert all(h(p)==digest for p,digest in base['inputs'].items())
    sources=tuple(s for s in base['signature']['sources'] if s!='tests/source_nmi_fixture.S')+(
        'src/source_work.S','src/source_nmi_event.S','src/timed_oam.S','src/ending.S','tests/source_work_live_fixture.S')
    flags=('-DSPY_BANKED_STATE=1','-I../src','-I../tests','-Wl,-Tdata=0x800900,--wrap=spy_source_io_time,--wrap=spy_source_clock_event',
        '-Wl,'+','.join('--undefined='+n for n in ('test_source_work_live','spy_timed_oam_publish_9085','spy_timed_oam_copy_909a','spy_ending_wait_ea82')))
    elf,symbols=build(args,'source-work-live',sources,flags);d=elf.parent;a=lambda n:symbols[n]&65535
    inputs=dict(base['inputs'])
    for p in (*sources,'tools/check_source_work_live.py','src/source_abi.h','src/timed_nmi.h','src/source_clock.h','tests/source_nmi_fixture.S'):
        inputs[str((ROOT/p).resolve())]=h(ROOT/p)
    rows=[(entry,t) for entry in (0x9085,0x909a) for t in (1,2,6,7,10,15,16,17,255,256,257,1023,2048,4095,4103)]
    rows.extend((0x9085,t) for t in (4104,4114,5000,5398,5399))
    rows.extend((0xea82,t) for t in (1,3,4,6,7,9,10,16,31,64,255,256,1023,4095,16384,29780))
    check_nmi.Bus=Bus;rom=Rom.read(source_rom());results=[];replays=0;digest=sha256();abi=set()
    with Primary(parent/'reference-live') as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0')
        assert a('spy_oam')==0xd1c and a('spy_line_admission')==0xe34 and a('__bss_end')<0xd1c
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();guards=[]
        for lo,hi in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x1b000)):
            raw=bytes((i*73+(i>>9)+31)&255 for i in range(lo,hi));write_memory(emu,'SPIRAM',lo,raw);guards.append((lo,raw))
        internal=[]
        for lo,hi in ((a('__bss_end'),0xd1c),(0xe1c,0xe34),(0xed4,0x1000)):
            raw=bytes((i*29+53)&255 for i in range(lo,hi));write_memory(emu,'SRAM',lo,raw);internal.append((lo,raw))
        for index,(entry,deadline) in enumerate(rows):
            row=original(MPU,rom,primary,index,entry,deadline)
            target={0x9085:'spy_timed_oam_publish_9085',0x909a:'spy_timed_oam_copy_909a',0xea82:'spy_ending_wait_ea82'}[entry]
            def setup():
                stop('call_run');write_regions(emu,[('SPIRAM',0x10000,row['before']),('SPIRAM',0x15000,row['video']),
                    ('SRAM',a('spy_device_context'),row['device']),('SRAM',a('spy_source_clock_context'),struct.pack('<IIBBH',row['start'],(row['start']+deadline)&0xffffffff,1,0,0)),
                    ('SRAM',a('spy_timed_nmi_context'),bytes(5)),('SRAM',a('spy_timed_ppu_high'),bytes(13)),
                    ('SRAM',a('live_work_target'),struct.pack('<HB',symbols[target]//2,row['source_a'])+b'\0'),
                    ('SRAM',a('call_target'),struct.pack('<H',symbols['test_source_work_live']//2)+bytes(7))])
            setup()
            if target not in abi:
                stop(target);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(target,'ABI',r)
                assert after['regs'][1]==0;abi.add(target)
            def observe():
                stop('call_done');vals,regs=read_regions(emu,[('SRAM',a('call_status'),1),('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),
                    ('SRAM',a('spy_device_context'),60),('SRAM',a('spy_source_clock_context'),12),('SRAM',a('spy_timed_nmi_context'),5),
                    ('SRAM',a('live_work_events'),1),('SRAM',a('snmi_count'),2),('SPIRAM',0x1b000,len(row['feed']))])
                assert vals[0]==b'\0',(index,entry,deadline,'status',vals[0])
                expected=row['after'];assert vals[1][:0x160]+vals[1][0x200:]==expected[:0x160]+expected[0x200:],(index,'RAM')
                assert vals[2]==row['video_after'],(index,'video/OAM')
                assert vals[3]==row['device_after'],(index,'device/APU')
                assert vals[4]==struct.pack('<IIBBH',row['end'],(row['start']+deadline)&0xffffffff,0,0,row['last_pc']),(index,'source clocks',vals[4].hex(),row['end'])
                assert vals[5][:3]==bytes(3) and vals[6]==b'\1' and int.from_bytes(vals[7],'little')==len(row['feed'])//10
                assert vals[8]==row['feed'],(index,'native-produced NMI bus times')
                assert regs['regs'][1]==0;return b''.join(vals)
            observed=observe()
            if index%7==0:setup();assert observe()==observed;replays+=1
            digest.update(observed);results.append(dict(entry=entry,deadline=deadline,source_cycles=(row['end']-row['start'])&0xffffffff,nmi_cycles=row['nmi_cycles'],source_instructions=row['steps']))
            if index%10==0:print('PASS: continuous source work/NMI',index+1,len(rows),hex(entry),deadline,flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for lo,raw in guards:assert emu.memory('SPIRAM',lo,len(raw))==raw
        for lo,raw in internal:assert emu.memory('SRAM',lo,len(raw))==raw,('SRAM guard',hex(lo))
    assert all(h(p)==v for p,v in inputs.items())
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,sources=inputs,
        fixture_elf_sha256=h(elf),parent_fixture_manifest_sha256=h(parent/'fixture.json'),emulator_sha256=h(args.emulator),
        cases=len(rows),snapshot_replays=replays,abi_checked=sorted(abi),results=results,state_digest=digest.hexdigest(),
        production_event_binding_selected=True,input_bus_timing_feed=False,input_nmi_duration=False,
        source_phase_qualified=False,whole_game_work_covered=False,live_gameplay_integrated=False)
    write_if_changed(d/'report.json',json.dumps(report,indent=2)+'\n');print('PASS: continuous timed native work and production NMI binding',len(rows),'cases',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
