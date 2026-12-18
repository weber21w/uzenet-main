#!/usr/bin/env python3
"""Check continuous native work with PPU/CPU-derived NMI entry and native timing.

Only initial source/device/phase state and callable work entry are inputs.
There are no eligible deadlines, bus timing packets or handler-duration inputs.
This fixture covers OAM and countdown work, not complete gameplay/startup or
physical raster coexistence. Nested source NMI entry is not qualified here.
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
from check_fat import build,write_memory
from check_audio_bus import read_regions,write_regions
from check_source_phase import packet
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed
import check_nmi


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


class Phase:
    def __init__(self,exe,state):
        self.state=state;self.process=subprocess.Popen([str(exe)],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
    def command(self,n,op=0,value=0):
        assert 0<=n<=65535
        self.process.stdin.write(self.state+struct.pack('<HBBB',n,op,value,0));self.process.stdin.flush()
        out=self.process.stdout.read(30);assert len(out)==30 and out[0]==0,('phase reference',out)
        self.state=out[1:28];return out
    def sync(self,time,op=0,value=0):
        delta=(time-int.from_bytes(self.state[:4],'little'))&0xffffffff
        if delta or op:self.command(delta,op,value)
    def close(self):
        self.process.stdin.close();assert self.process.wait(timeout=5)==0;self.process.stdout.close()


class Bus(check_nmi.Bus):
    def __init__(self,*args,phase):super().__init__(*args);self.phase=phase
    def boundary(self):return True
    def event(self,kind,address,value):
        time=self.when(kind);op=3 if kind==0 and address==0x2002 else 1 if kind==1 and address==0x2000 else 2 if kind==1 and address==0x2001 else 0
        self.phase.sync(time,op,value)
        return super().event(kind,address,value)
    def __getitem__(self,address):
        if address==0x2002:
            self.event(0,address,0);self.latch=0;return self.phase.state[26]
        return super().__getitem__(address)
    def __setitem__(self,address,value):
        if isinstance(address,int) and address in (0x2006,0x2007):self.event(1,address,value)
        super().__setitem__(address,value)


def cases():
    positions=((240,338),(240,340),(241,0),(239,339),(235,0),(200,0),(-1,339))
    for entry in (0x9085,0x909a,0xea82):
        for alignment in range(4):
            for scan,dot in positions:
                yield entry,alignment,scan,dot,2 if entry==0xea82 else 0,0
    # Full countdown interactions with each original PPU request type, masks
    # blanked by the handler, and multiple source frame lengths.
    for request in (0x40,0x80,2,4,8,16,32,1):
        for count in (1,3):yield 0xea82,3,240,337,count,request
    yield 0xea82,0,240,340,3,255


def original(MPU,rom,primary,exe,index,spec):
    entry,alignment,scan,dot,count,request=spec;rng=random.Random(0x2418066+index)
    before=bytearray(2048);before[0]=0x88;before[1]=0x1e;before[7]=request;before[0xe2]=1
    before[0x62]=index%3;before[0x200:0x400]=rng.randbytes(512);before[0x100:0x160]=rng.randbytes(96)
    primary.reset();start=0xfffffff0 if index%7==0 else 0;primary.time=start
    device=bytes([0x88,0,0,0,0,0,0,0])+primary.state()
    phase_initial=packet(scan=scan,dot=dot,frame=2+(index&1),ctrl=0x88,mask=0x1e,vbl=0,line=0,prev_line=0,
        alignment=alignment,time=start,cycles=0)[:27]
    phase=Phase(exe,phase_initial)
    video=bytes(2048+32)+bytes([0x1e,0,0,0])+rng.randbytes(256)
    bus=Bus(rom,bytes(before),video,device,primary,start,phase=phase);cpu=MPU(memory=bus,pc=entry);bus.cpu=cpu
    source_a=count if entry==0xea82 else (index*29+0xa5)&255;cpu.a=source_a;cpu.sp=0xfd;cpu.p=0x20
    bus[0x1fe:0x200]=[255,0x6f];events=0;work_steps=0;handler_steps=0;last_pc=entry;selected=0
    def step():
        bus.pc=cpu.pc;cpu.step();phase.sync((start+cpu.processorCycles)&0xffffffff)
    try:
        while cpu.pc!=0x7000:
            last_pc=cpu.pc;step();work_steps+=1;assert work_steps<(2000000 if entry==0xf11d else 100000)
            while phase.state[22]:
                selected=next((b for b in check_nmi.PRIORITY if bus[7]&b),0)
                phase.command(0,4);cpu.nmi();events+=1;assert events<=(512 if entry==0xf11d else 4)
                if entry==0xf11d and events%32==0:print('Original expiry phase progress:',events,'NMIs,',work_steps,'work instructions',flush=True)
                # py65 RTI restores the source PC; match against the saved
                # foreground return address rather than host-selected phases.
                saved_pc=cpu.memory[0x100+((cpu.sp+2)&255)]|(cpu.memory[0x100+((cpu.sp+3)&255)]<<8)
                while True:
                    step();handler_steps+=1;assert handler_steps<100000
                    assert not phase.state[22],('nested source NMI outside fixture qualification',index,hex(cpu.pc))
                    if cpu.pc==saved_pc:break
                primary.sync((start+cpu.processorCycles)&0xffffffff)
        end=(start+cpu.processorCycles)&0xffffffff
        picture=bytes(bus.nametables)+bytes(bus.palette)+bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([selected])+bus.oam
        feed=b''.join(raw+struct.pack('<H',pc) for raw,pc in zip(bus.io,bus.pcs))
        return dict(before=bytes(before),video=video,device=device,phase_before=phase_initial,after=bytes(bus[:2048]),
            video_after=picture,device_after=bus.device(),phase_after=phase.state,start=start,end=end,feed=feed,
            source_a=source_a,events=events,last_pc=last_pc,work_steps=work_steps,handler_steps=handler_steps)
    finally:phase.close()


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    base_dir=ROOT/'data/tests/source-nmi';base=json.loads((base_dir/'fixture.json').read_text())
    assert all(h(p)==digest for p,digest in base['inputs'].items())
    phase_report=json.loads((ROOT/'data/tests/source-phase/report.json').read_text());assert phase_report['passed']
    for p,digest in phase_report['sources'].items():assert h(ROOT/p)==digest,p
    sources=tuple(p for p in base['signature']['sources'] if p!='tests/source_nmi_fixture.S')+(
        'src/source_phase.S','src/source_phase_bridge.S','src/source_phase_work.S','src/timed_oam.S','src/ending.S','tests/source_phase_live_fixture.S')
    if args.expiry_delay:sources+=('src/time_expiry.S',)
    flags=('-DSPY_BANKED_STATE=1','-I../src','-I../tests',
        '-Wl,-Tdata=0x800900,--wrap=spy_source_io_time,--wrap=spy_source_clock_advance,--wrap=spy_timed_nmi_cpu_read,--wrap=spy_timed_nmi_cpu_write,--wrap=spy_timed_nmi_abort,--wrap=spy_timed_nmi_apply_8066',
        '-Wl,'+','.join('--undefined='+n for n in ('test_phase_work','spy_timed_oam_publish_9085','spy_timed_oam_copy_909a','spy_ending_wait_ea82',*(('spy_expiry_delay_f11d',) if args.expiry_delay else ()))))
    elf,symbols=build(args,'phase-expiry' if args.expiry_delay else 'phase-work',sources,flags);d=elf.parent;a=lambda n:symbols[n]&65535
    inputs=dict(base['inputs'])
    for p in (*sources,'src/source_phase.h','tools/check_phase_work.py','tests/source_phase_reference.cpp','data/reference-source-phase/methods.inc'):
        inputs[str((ROOT/p).resolve())]=h(ROOT/p)
    rows=[(0xf11d,3,240,338,0,0)] if args.expiry_delay else list(cases())
    if args.limit:rows=rows[:args.limit]
    rom=Rom.read(source_rom());results=[];digest=sha256();abi=set();replays=0
    with Primary(base_dir/'reference-live') as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0')
        assert a('spy_oam')==0xd1c and a('spy_line_admission')==0xe34 and a('__bss_end')<0xd1c
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();guards=[]
        for lo,hi in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x1b000)):
            raw=bytes((i*73+(i>>9)+31)&255 for i in range(lo,hi));write_memory(emu,'SPIRAM',lo,raw);guards.append((lo,raw))
        internal=[]
        for lo,hi in ((a('__bss_end'),0xd1c),(0xe1c,0xe34),(0xed4,0x1000)):
            raw=bytes((i*29+53)&255 for i in range(lo,hi));write_memory(emu,'SRAM',lo,raw);internal.append((lo,raw))
        for index,spec in enumerate(rows):
            row=original(MPU,rom,primary,ROOT/'data/reference-source-phase/reference',index,spec)
            target={0x9085:'spy_timed_oam_publish_9085',0x909a:'spy_timed_oam_copy_909a',0xea82:'spy_ending_wait_ea82',0xf11d:'spy_expiry_delay_f11d'}[spec[0]]
            def setup():
                stop('call_run');write_regions(emu,[('SPIRAM',0x10000,row['before']),('SPIRAM',0x15000,row['video']),
                    ('SRAM',a('spy_device_context'),row['device']),('SRAM',a('spy_source_clock_context'),struct.pack('<IIBBH',row['start'],0,0,0,0)),
                    ('SRAM',a('spy_timed_nmi_context'),bytes(5)),('SRAM',a('spy_timed_ppu_high'),bytes(13)),
                    ('SRAM',a('spy_source_phase_context'),row['phase_before']+bytes(2)),
                    ('SRAM',a('phase_live_target'),struct.pack('<HBH',symbols[target]//2,row['source_a'],0)),
                    ('SRAM',a('call_target'),struct.pack('<H',symbols['test_phase_work']//2)+bytes(7))])
            setup()
            if target not in abi:
                stop(target);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(target,'ABI',r)
                assert after['regs'][1]==0;abi.add(target)
            def observe():
                stop('call_done');vals,regs=read_regions(emu,[('SRAM',a('call_status'),1),('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),
                    ('SRAM',a('spy_device_context'),60),('SRAM',a('spy_source_clock_context'),12),('SRAM',a('spy_source_phase_context'),29),
                    ('SRAM',a('phase_live_events'),2),('SRAM',a('snmi_count'),2),('SPIRAM',0x1b000,len(row['feed']))])
                assert vals[0]==b'\0',(index,spec,'status',vals[0])
                expected=row['after'];assert vals[1][:0x160]+vals[1][0x200:]==expected[:0x160]+expected[0x200:],(index,spec,'RAM')
                assert vals[2]==row['video_after'],(index,spec,'video',[(i,x,y) for i,(x,y) in enumerate(zip(vals[2],row['video_after'])) if x!=y][:12])
                assert vals[3]==row['device_after'],(index,spec,'device/APU')
                assert vals[4]==struct.pack('<IIBBH',row['end'],0,0,0,row['last_pc']),(index,spec,'clock')
                assert vals[5][:27]==row['phase_after'] and vals[5][27:]==bytes(2),(index,spec,'phase',vals[5].hex(),row['phase_after'].hex())
                assert int.from_bytes(vals[6],'little')==row['events'] and int.from_bytes(vals[7],'little')==len(row['feed'])//10,(index,spec,'events')
                assert vals[8]==row['feed'],(index,spec,'native-derived bus timestamps')
                assert regs['regs'][1]==0;return b''.join(vals)
            observed=observe()
            if index%17==0 and not args.expiry_delay:setup();assert observe()==observed;replays+=1
            digest.update(observed);results.append(dict(entry=spec[0],alignment=spec[1],initial_scanline=spec[2],initial_dot=spec[3],countdown=spec[4],request=spec[5],
                nmi_events=row['events'],source_cycles=(row['end']-row['start'])&0xffffffff,work_instructions=row['work_steps'],handler_instructions=row['handler_steps']))
            if index%10==0:print('PASS: phase-derived continuous work',index+1,len(rows),spec,'NMIs',row['events'],flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for lo,raw in guards:assert emu.memory('SPIRAM',lo,len(raw))==raw
        for lo,raw in internal:assert emu.memory('SRAM',lo,len(raw))==raw,('SRAM guard',hex(lo))
    assert all(h(p)==digest for p,digest in inputs.items())
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,sources=inputs,
        fixture_elf_sha256=h(elf),phase_report_sha256=h(ROOT/'data/tests/source-phase/report.json'),reference_sha256=h(ROOT/'data/reference-source-phase/reference'),
        native_nmi_fixture_sha256=h(base_dir/'fixture.json'),emulator_sha256=h(args.emulator),cases=len(rows),snapshot_replays=replays,abi_checked=sorted(abi),
        results=results,state_digest=digest.hexdigest(),input_deadlines=False,input_bus_timing=False,input_nmi_duration=False,
        power_on_sync_qualified=False,nested_source_nmi_qualified=False,whole_game_work_covered=False,live_gameplay_integrated=False,physical_irq_qualified=False)
    write_if_changed(d/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n');print('PASS: native phase-derived work/NMI',len(rows),'cases',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);p.add_argument('--expiry-delay',action='store_true');main(p.parse_args())
