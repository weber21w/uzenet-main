#!/usr/bin/env python3
"""Original full NMI versus native AVR RAM/video/OAM and computed APU counters.

The original ROM executes on the host. Its bus timestamps feed a test-only
provider; the native device adapter computes status without supplied read
results. This proves call semantics and replay at an explicit boundary, not
production NMI placement, physical raster deadlines or waveform output.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import sys
from apu_live import Primary,compile_reference
from check_audio import SOURCES as BASE_SOURCES
from check_audio_bus import original as audio_original,read_regions,write_regions
from check_fat import build,write_memory
from check_ppu import PRIORITY,VideoMemory,cases as video_cases
from mainloop_oracle import WorkEmulator
from nmi_devices_oracle import run as check_devices
from prepare_nmi_reference import COMMIT as PIN,DMA_SHA,DMA_SOURCE,prepare as prepare_nmi
from resident_fixture import prepare
from rom import ROOT,Rom,source_rom,write_if_changed

class Bus(VideoMemory):
    def __init__(self,rom,before,video,device,primary,start):
        super().__init__(rom,before,video[:2048],video[2048:2080],video[2080:])
        self.rom=rom;self.control=device[0];self.oamaddr=device[1]
        self.scroll=bytearray(device[2:4]);self.latch=device[4]
        self.reserved=device[5:8];self.oam=bytearray(video[2084:])
        self.primary=primary;self.start=start;self.io=[];self.pcs=[];self.statuses=[];self.dma_stall=0
    def when(self,kind):
        opcode=self.rom.prg[self.pc-0x8000]
        assert opcode in ((0xad,) if kind==0 else (0x8d,0x9d)),(hex(self.pc),hex(opcode))
        return (self.start+self.cpu.processorCycles+self.cpu.cycletime[opcode])&0xffffffff
    def boundary(self):return 0x8066<=self.pc<=0x80a5 or 0x92fe<=self.pc<=0x930b
    def event(self,kind,address,value):
        time=self.when(kind);self.primary.sync(time)
        self.io.append(struct.pack('<IBHB',time,kind,address,value));self.pcs.append(self.pc)
        return time
    def __getitem__(self,address):
        if address==0x4015:
            self.event(0,address,0) # AD operand high $40 leaves open-bus bit 5 clear.
            result=self.primary.command(2,value=0)[1];self.statuses.append(result);return result
        if address==0x2002:
            if self.boundary():self.event(0,address,0)
            self.latch=0;return 0 # Only the latch-reset effect is used by this source NMI.
        return super().__getitem__(address)
    def __setitem__(self,address,value):
        if isinstance(address,int):
            if address==0x4014:
                time=self.event(1,address,value);assert value==2
                for i in range(256):self.oam[(self.oamaddr+i)&255]=super().__getitem__(0x200+i)
                # In pinned Mesen's CycleCount convention, StartCpuCycle increments
                # before the access. Halt + optional alignment + 512 transfer clocks.
                self.dma_stall=513+(not(time&1));self.cpu.processorCycles+=self.dma_stall
                return
            if 0x4000<=address<=0x4017:
                self.event(1,address,value)
                assert self.primary.command(1,address,value)[0]==0,(hex(address),value)
                return
            if address in (0x2000,0x2001,0x2003,0x2005):
                if self.boundary():self.event(1,address,value)
                if address==0x2000:self.control=value;return
                if address==0x2003:self.oamaddr=value;return
                if address==0x2005:
                    self.scroll[self.latch]=value;self.latch^=1;return
        super().__setitem__(address,value)
    def device(self):
        return bytes([self.control,self.oamaddr,*self.scroll,self.latch])+self.reserved+self.primary.state()


def original(MPU,rom,primary,name,before,video,device,start,seed=0):
    primary_before=primary.state();assert primary_before==device[8:]
    bus=Bus(rom,before,video,device,primary,start)
    cpu=MPU(memory=bus,pc=0x7000);bus.cpu=cpu
    cpu.a=(seed*11+0xa5)&255;cpu.x=(seed*13+0x17)&255;cpu.y=(seed*19+0xe2)&255
    cpu.p=0x20|(seed&0xc7);cpu.sp=0xfd # Game clears D; py65's decimal ALU is not the NES ALU.
    saved=(cpu.a,cpu.x,cpu.y,cpu.p,cpu.sp)
    cpu.nmi()
    assert cpu.pc==0x8066
    for steps in range(100000):
        bus.pc=cpu.pc;cpu.step()
        if cpu.pc==0x7000:break
    else:raise AssertionError(('Original NMI failed to return',name,hex(cpu.pc)))
    # py65's RTI forces its BREAK bookkeeping bit; compare actual CPU flags.
    assert (cpu.a,cpu.x,cpu.y,cpu.p&~0x10,cpu.sp)==(*saved[:3],saved[3]&~0x10,saved[4]),(name,saved,cpu.p)
    end=(start+cpu.processorCycles)&0xffffffff;primary.sync(end)
    selected=next((b for b in PRIORITY if before[7]&b),0)
    picture=bytes(bus.nametables)+bytes(bus.palette)+bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([selected])+bus.oam
    return dict(name=name,before=before,after=bytes(bus[:2048]),video=video,video_after=picture,
        device=device,device_after=bus.device(),feed=b''.join(bus.io),end=end,
        source_cycles=cpu.processorCycles,source_instructions=steps+1,source_io_pcs=bus.pcs,
        statuses=bus.statuses,dma_stall=bus.dma_stall)


def scenarios(MPU,rom,primary):
    rng=random.Random(0x8066)
    def device():return rng.randbytes(4)+bytes([rng.randrange(2)])+rng.randbytes(3)+primary.state()
    for index,(name,before,nt,pal,regs) in enumerate(video_cases()):
        primary.reset();state=bytearray(before);state[0xe2]=1
        # Keep distinct live source and stale external images in the native fixture.
        yield original(MPU,rom,primary,'video/'+name,bytes(state),nt+pal+regs+rng.randbytes(256),device(),index&1,index)
    path=ROOT/'data/reference-scheduler/video.bin';raw=path.read_bytes()
    report=json.loads(path.with_name('report.json').read_text())
    assert sha256(raw).hexdigest()==report['video_capture_sha256'] and raw[:8]==b'SPYPPU01'
    for index,offset in enumerate(range(8,len(raw),8266)):
        frame,cycles,mask,_=struct.unpack_from('<IIBB',raw,offset)
        before=raw[offset+10:offset+2058];picture=raw[offset+2058:offset+4138]
        primary.reset()
        # These are captured PPU-entry inputs re-enclosed in a fresh full-NMI
        # execution, not independently captured whole-NMI/APU-state outputs.
        yield original(MPU,rom,primary,f'captured-input/{index}-frame-{frame}',before,
            picture+bytes([mask,0,0,0])+rng.randbytes(256),device(),cycles&1,index)
    templates=video_cases()
    for name,command in [('music',0),('music',1),*(('effect',i) for i in range(15))]:
        primary.reset();state=bytearray(2048);state[0]=0x88;state[1]=0x1e
        header=audio_original(MPU,rom,primary,0xcd33 if name=='music' else 0xcd3d,bytes(state),0,command)
        state=header['after'];start=header['end']+100;video=bytes(2048+32)+bytes([0x1e,0,0,0])+rng.randbytes(256)
        dev=bytes(8)+primary.state();mask=15 if name=='music' else 16
        for frame in range(20000):
            state=bytearray(state);template=templates[(frame*97+command*13)%len(templates)][1]
            state[7]=PRIORITY[frame%8] if frame%9 else 0xff
            state[0x62]=frame%3;state[0x81]=48;state[0xd]=state[0xbb]=0
            state[0x100:0x160]=template[0x100:0x160];state[0x400:0x484]=template[0x400:0x484]
            row=original(MPU,rom,primary,f'{name}-{command}/nmi-{frame}',bytes(state),video,dev,start,frame)
            yield row;state=row['after'];video=row['video_after'];dev=row['device_after']
            start+=29780+(frame&1)
            if not state[0xd3]&mask and frame>=8:break
        else:raise AssertionError((name,command,'unterminated'))


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/tests/nmi';generated=prepare(directory)
    write_if_changed(directory/'nmi_base_fixture.S',(ROOT/'tests/ending_fixture.S').read_text())
    prepare_nmi()
    executable=compile_reference(directory);rom=Rom.read(source_rom())
    sources=('src/nmi.S','src/source_devices.S','src/apu_bus.S','src/apu_model.S','src/resident_ppu.S',
        *('src/resident_state.S' if p=='src/source_data.S' else 'src/resident_oam.S' if p=='src/oam_publish.S' else p
          for p in BASE_SOURCES if p not in ('tests/audio_fixture.S','src/state_cache.S')),'tests/nmi_fixture.S')
    extra=('-DSPY_BANKED_STATE=0','-DSPY_WRAP_GFX=1','-include','../src/resident_state_abi.h',
        '-Wl,-Tdata=0x800900,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8',
        '-Wl,'+','.join('--undefined='+s for s in ('spy_nmi_apply_8066','spy_nmi_interrupt_8066','spy_nmi_dma_92fe','spy_device_reset','test_nmi_call','test_device_call')))
    elf,symbols=build(args,'nmi',(*sources,str(Path(args.kernel).resolve()/'spiram.s')),extra)
    paths=(*sources,'src/nmi.h','src/source_devices.h','src/apu_bus.h','src/apu_model.h','src/source_abi.h',
        'src/ppu_config.h','src/state_access.h','src/resident_state.h','src/resident_state_abi.h','src/storage_config.h',
        'data/storage.inc','data/nmi-outline.bin','tools/check_nmi.py','tools/nmi_devices_oracle.py','tools/prepare_nmi_reference.py','tools/check_audio_bus.py','tools/apu_live.py',
        'tools/resident_fixture.py','tools/check_ppu.py','tests/ending_fixture.S','tests/menu_call_fixture.S','tests/ending_io_fixture.S',
        *generated[:2],str((directory/'nmi_base_fixture.S').relative_to(ROOT)),DMA_SOURCE,'default/Makefile',
        'data/reference-nmi/sources.json','data/reference-nmi/sources/Mesen-LICENSE',
        'data/reference-scheduler/video.bin','data/reference-scheduler/report.json',
        'data/reference-apu/sources.json','data/reference-apu/sources/ApuFrameCounter.h','data/reference-apu/sources/ApuLengthCounter.h',
        'tests/apu_bus_live.cpp',*(str(p.relative_to(ROOT)) for p in (ROOT/'tests/apu_reference').rglob('*') if p.is_file()))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    results=[];abi=set();statuses=set();dma_stalls=set();state_hash=sha256();trace_hash=sha256();io_count=0;cycles=[];seen_sreg=set()
    with Primary(executable) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(symbol):emu.command(f"RUN_TO {symbols[symbol]//2}");emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready')
        # IO debugger addresses include the register file: SREG is $5F.
        # These CLI fixtures have no physical timer ISR; exercise I as data.
        emu.command('WRITE_MEM IO 110 0 0 0')
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();assert emu.memory('SPIRAM',0,len(payload))==payload
        guards=[]
        for begin,end in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x1b000),(0x1b200,0x20000)):
            guard=bytes((i*73+(i>>9)+31)&255 for i in range(begin,end));write_memory(emu,'SPIRAM',begin,guard);guards.append((begin,guard))
        internal_start=symbols['__bss_end']&65535;assert internal_start<0xf00
        internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000));write_memory(emu,'SRAM',internal_start,internal)
        for index,row in enumerate(scenarios(MPU,rom,primary)):
            if args.limit and index>=args.limit:break
            events=len(row['feed'])//8;assert events<=64
            feed=row['feed']+bytes([0x97])*(512-len(row['feed']))
            # A deliberately stale snapshot catches accidental SPI-backed reads
            # of source buffers while the full resident image is authoritative.
            snapshot=bytes(v^0xa7 for v in row['before'])
            def prepare_call(symbol):
                stop('call_run')
                write_regions(emu,[('SPIRAM',0x10000,snapshot),('SRAM',0x100,row['before']),
                    ('SPIRAM',0x15000,row['video']),('SPIRAM',0x1b000,feed),
                    ('SRAM',symbols['spy_device_context']&65535,row['device']),
                    ('SRAM',symbols['spy_nmi_status']&65535,b'\xff'),
                    ('SRAM',symbols['nmi_target']&65535,struct.pack('<HI',symbols[symbol]//2,row['end'])+bytes([0,events])),
                    ('SRAM',symbols['call_target']&65535,struct.pack('<H',symbols['test_nmi_call']//2)+bytes(7))])
                # Bypass fixture source_load: test deliberately provides a stale SPI snapshot.
                stop('spy_state_load');emu.command('STEP_OUT');emu.wait();write_memory(emu,'SRAM',0x100,row['before'])
            def observe(symbol):
                stop('call_done')
                vals,registers=read_regions(emu,[('SRAM',symbols['call_status']&65535,1),('SPIRAM',0x10000,2048),
                    ('SPIRAM',0x15000,2340),('SRAM',symbols['spy_device_context']&65535,60),
                    ('SPIRAM',0x1b000,512),('SRAM',symbols['nmi_io_count']&65535,1),('SRAM',symbols['spy_nmi_status']&65535,1)])
                assert vals[0]==b'\0',(row['name'],'Native status',list(vals[0]))
                if symbol=='spy_nmi_interrupt_8066':assert vals[6]==b'\0',(row['name'],'Interrupt status',list(vals[6]))
                actual=vals[1];expected=row['after']
                assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:],(row['name'],'RAM',[(hex(i),a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b and not 0x160<=i<0x200][:16])
                assert vals[2]==row['video_after'],(row['name'],'Video/OAM',[(hex(i),a,b) for i,(a,b) in enumerate(zip(vals[2],row['video_after'])) if a!=b][:16])
                assert vals[3]==row['device_after'],(row['name'],'Device/APU',[(i,a,b) for i,(a,b) in enumerate(zip(vals[3],row['device_after'])) if a!=b][:16])
                assert vals[4]==feed and vals[5]==bytes([events]),(row['name'],'Feed/order')
                assert registers['regs'][1]==0
                return actual,vals[2],vals[3]
            observed=[]
            for symbol in ('spy_nmi_apply_8066','spy_nmi_interrupt_8066'):
                prepare_call(symbol)
                stop(symbol);before=emu.command('READ_REGS');start_cycle=before['cycle']
                if symbol=='spy_nmi_interrupt_8066' and index<256:
                    emu.commands([f'WRITE_REG R{r} {(r*37+index)&255}' for r in range(32)]+[f'WRITE_MEM IO 95 {index}'])
                    before=emu.command('READ_REGS')
                    assert before['sreg']==index,('SREG input not set',index,before['sreg'])
                    assert before['regs']==[(r*37+index)&255 for r in range(32)]
                    seen_sreg.add(before['sreg'])
                emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                check=range(32) if symbol=='spy_nmi_interrupt_8066' else (*range(2,18),28,29)
                for r in check:assert before['regs'][r]==after['regs'][r],(symbol,'ABI',r,before['regs'][r],after['regs'][r])
                if symbol=='spy_nmi_interrupt_8066':
                    assert before['sreg']==after['sreg'],('Interrupt SREG',before['sreg'],after['sreg'])
                    emu.commands(['WRITE_REG R1 0','WRITE_REG R24 0','WRITE_MEM IO 95 0'])
                abi.add(symbol)
                cycles.append(after['cycle']-start_cycle)
                observed.append(observe(symbol))
            assert observed[0]==observed[1],(row['name'],'Context-preserving replay')
            statuses.update(row['statuses']);dma_stalls.add(row['dma_stall']);io_count+=events
            state_hash.update(row['before']+row['after']+row['video_after']+row['device_after']);trace_hash.update(row['feed'])
            results.append({k:row[k] for k in ('name','source_cycles','source_instructions','source_io_pcs','dma_stall')})
            if index%100==0:print(f"PASS: full NMI {index+1} ({row['name']}, {events} boundaries)",flush=True)
        device_apis=check_devices(emu,symbols,primary,rom)
        print(f"PASS: source device APIs {device_apis['cases']} cases, {device_apis['snapshot_replays']} replays",flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for begin,guard in guards:assert emu.memory('SPIRAM',begin,len(guard))==guard,('External guard',hex(begin))
        assert emu.memory('SRAM',internal_start,len(internal))==internal,'Internal guard'
        primary_stream_hash=sha256(b''.join(primary.events)).hexdigest()
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,calls=len(results),native_calls=len(results)*2,
        device_events=io_count,snapshot_replays=len(results),native_entries_verified=sorted(abi),
        computed_status_values=sorted(statuses),dma_stall_clocks=sorted(dma_stalls),sources=hashes,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(executable.read_bytes()).hexdigest(),
        state_and_output_sha256=state_hash.hexdigest(),bus_timestamp_feed_sha256=trace_hash.hexdigest(),
        primary_command_stream_sha256=primary_stream_hash,native_body_cycles_min=min(cycles),native_body_cycles_max=max(cycles),
        device_context_bytes=60,oam_bytes=256,device_apis=device_apis,cpu_stack_excluded='$0160..$01FF',
        interrupt_sreg_values_tested=sorted(seen_sreg),
        dma_timing_reference={'url':f'https://github.com/SourMesen/Mesen2/blob/{PIN}/Core/NES/NesCpu.cpp','sha256':DMA_SHA,
            'scope':'Analytically derived no-DMC halt/alignment/transfer rule in the pinned CycleCount convention; not independent DMA hardware capture.'},
        captured_inputs=sum(r['name'].startswith('captured-input/') for r in results),independent_whole_nmi_captures=0,
        production_source_clock_integrated=False,production_raster_integrated=False,waveform_output_implemented=False,
        full_game_rollback_implemented=False,results=results)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: full NMI {len(results)} original calls, {len(results)*2} native calls, {io_count} boundaries',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');p.add_argument('--limit',type=int);main(p.parse_args())
