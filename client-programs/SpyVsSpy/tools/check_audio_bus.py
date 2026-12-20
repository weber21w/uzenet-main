#!/usr/bin/env python3
"""Closed-loop original/native audio with source-timestamped APU counter status.

Original 6502 instruction execution supplies bus timestamps in this fixture.
Native routines supply register requests and consume computed native status,
not supplied status bytes. This is not production source-clock/NMI scheduling,
waveform generation, independent gameplay capture or whole-game rollback.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from apu_live import Primary,compile_reference
from check_audio import SOURCES as BASE_SOURCES
from check_fat import build,write_memory
from audio_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed

FUNCTIONS={0xcd06:'spy_audio_tick_cd06',0xcd33:'spy_music_start_cd33',0xcd3d:'spy_effect_start_cd3d',
 0xd145:'spy_direct_audio_d145',0xd1c1:'spy_direct_noise_d1c1',0xd1e5:'spy_direct_pulse_d1e5',0xd210:'spy_direct_guard_d210',
 0xff6f:'spy_ending_noise_start_ff6f',0xffb8:'spy_ending_noise_stop_ffb8',0xffc1:'spy_ending_noise_shift_ffc1'}

def write_regions(emu,regions):
    requests=[f"WRITE_MEM {region} {address+start} "+' '.join(map(str,value[start:start+256]))
              for region,address,value in regions for start in range(0,len(value),256)]
    replies=emu.commands(requests)
    assert sum(r['written'] for r in replies)==sum(len(v) for _,_,v in regions)

def read_regions(emu,regions):
    requests=[f"READ_MEM {region} {address+start} {min(256,size-start)}"
              for region,address,size in regions for start in range(0,size,256)]
    replies=emu.commands([*requests,'READ_REGS']);offset=0;values=[]
    for _,_,size in regions:
        count=(size+255)//256
        value=bytes(b for r in replies[offset:offset+count] for b in r['values'])
        assert len(value)==size;values.append(value);offset+=count
    return values,replies[-1]

class Bus:
    def __init__(self,rom,ram,primary,start):
        self.rom=rom;self.ram=bytearray(ram);self.primary=primary;self.start=start;self.io=[];self.outputs=[];self.pcs=[]
    def when(self,kind):
        # These source routines use AD for status reads and 8D/9D for writes.
        # All perform the access on their last instruction cycle. Assert this
        # instruction set rather than guessing bus timing for other opcodes.
        opcode=self.rom.prg[self.pc-0x8000]
        assert opcode in ((0xad,) if kind==0 else (0x8d,0x9d)),(hex(self.pc),hex(opcode))
        return self.start+self.cpu.processorCycles+self.cpu.cycletime[opcode]
    def event(self,kind,address,value):
        time=self.when(kind);self.primary.sync(time)
        if kind==0:result=self.primary.command(2,value=value);actual=result[1]
        elif address==0x2000:actual=0
        else:
            result=self.primary.command(1,address,value);assert result[0]==0,(address,value);actual=0
        self.io.append(struct.pack('<IBHB',time,kind,address,value))
        self.outputs.append(bytes([0,actual])+self.primary.state());self.pcs.append(self.pc)
        return actual
    def __getitem__(self,address):
        if address<0x2000:return self.ram[address&2047]
        if address>=0x8000:return self.rom.prg[address-0x8000]
        if address==0x4015:return self.event(0,address,0) # AD $4015's prior operand bus is $40: bit 5 clear.
        raise AssertionError(('Unexpected source read',hex(address)))
    def __setitem__(self,address,value):
        if address<0x2000:self.ram[address&2047]=value
        elif address==0x2000 or 0x4000<=address<=0x4017:self.event(1,address,value)
        else:raise AssertionError(('Unexpected source write',hex(address),value))


def original(MPU,rom,primary,pc,state,start,argument=0):
    before=primary.state();bus=Bus(rom,state,primary,start);cpu=MPU(memory=bus,pc=pc);bus.cpu=cpu
    cpu.a=argument;cpu.x=cpu.y=0;cpu.sp=0xfd;cpu.p=0x20;bus.ram[0x1fe:0x200]=b'\xff\x6f'
    for _ in range(200000):
        bus.pc=cpu.pc
        cpu.step()
        if cpu.pc==0x7000:break
    else:raise AssertionError(('Original audio did not return',hex(pc),hex(cpu.pc)))
    end=start+cpu.processorCycles;primary.sync(end)
    return dict(before=bytes(state),after=bytes(bus.ram),bus_before=before,bus_after=primary.state(),feed=b''.join(bus.io),output=b''.join(bus.outputs),pc=pc,argument=argument,end=end,source_cycles=cpu.processorCycles,source_io_pcs=bus.pcs)


def scenarios(MPU,rom,primary):
    cold=bytearray(2048);cold[0]=0x88;cold[1]=0x1e
    for name,command in [('music',0),('music',1),*(('effect',i) for i in range(15))]:
        primary.reset();state=bytes(cold);time=0
        row=original(MPU,rom,primary,0xcd33 if name=='music' else 0xcd3d,state,time,command)
        row['name']=f'{name}-{command}/header';yield row;state=row['after'];origin=row['end']+100
        mask=15 if name=='music' else 16
        for frame in range(20000):
            row=original(MPU,rom,primary,0xcd06,state,origin+frame*29780+frame//2)
            row['name']=f'{name}-{command}/tick-{frame}';yield row;state=row['after']
            if not state[0xd3]&mask:break
        else:raise AssertionError((name,command,'unterminated'))
        for tail in range(8):
            frame+=1;row=original(MPU,rom,primary,0xcd06,state,origin+frame*29780+frame//2)
            row['name']=f'{name}-{command}/tail-{tail}';yield row;state=row['after']
    # Exercise direct command/status guards interleaved with music and effects,
    # plus demo gating and actual ending-noise start/decay/stop requests.
    primary.reset();state=bytes(cold);time=0
    for frame in range(256):
        schedule=[]
        if frame==0:schedule.append((0xcd33,0))
        if frame%19==0:schedule.append((0xcd3d,(frame//19)%15))
        if frame%23==0:schedule.append((0xd145,(frame//23)%16))
        if frame%17==0:schedule.extend(((0xd210,0),(0xd1e5,0),(0xd1c1,0)))
        if frame==128:
            state=bytearray(state);state[0x7e2]=1;state=bytes(state);schedule.append((0xff6f,0))
        if frame==160:schedule.append((0xffc1,0))
        if frame==224:schedule.append((0xffb8,0))
        if frame in (96,104):
            state=bytearray(state);state[0xe2]=1 if frame==96 else 0;state=bytes(state)
        schedule.append((0xcd06,0));time=frame*29780+frame//2
        for item,(pc,argument) in enumerate(schedule):
            row=original(MPU,rom,primary,pc,state,time,argument);row['name']=f'mixed-{frame}-{item}-{pc:04x}'
            yield row;state=row['after'];time=row['end']+12


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/tests/audio-bus';directory.mkdir(parents=True,exist_ok=True)
    executable=compile_reference(directory);rom=Rom.read(source_rom())
    sources=('src/apu_bus.S','src/apu_model.S',*(p for p in BASE_SOURCES if p!='tests/audio_fixture.S'),'tests/audio_bus_fixture.S')
    paths=(*sources,'src/apu_bus.h','src/apu_model.h','src/source_abi.h','src/state_access.h','src/ppu_config.h','data/storage.inc',
     'tests/menu_call_fixture.S','tests/ending_fixture.S','tests/ending_io_fixture.S','tests/apu_bus_live.cpp','tools/check_audio_bus.py','tools/apu_live.py','tools/prepare_apu_reference.py',
     *(str(p.relative_to(ROOT)) for p in (ROOT/'tests/apu_reference').rglob('*') if p.is_file()),'data/reference-apu/sources.json',
     'data/reference-apu/sources/ApuFrameCounter.h','data/reference-apu/sources/ApuLengthCounter.h','data/reference-apu/sources/Mesen-LICENSE')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    flags=('-DSPY_BANKED_STATE=1','-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37',
           '-Wl,'+','.join('--undefined='+s for s in (*FUNCTIONS.values(),'test_audio_bus_call')))
    elf,symbols=build(args,'audio-bus',(*sources,str(Path(args.kernel).resolve()/'spiram.s')),flags)
    results=[];abi=set();statuses=set();replays=0;io_count=0;stream_hash=sha256();state_hash=sha256()
    with Primary(executable) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        emu.command(f"RUN_TO {symbols['main']//2}");emu.wait();emu.command('SD_RESET')
        emu.command(f"RUN_TO {symbols['call_ready']//2}");emu.wait()
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();assert emu.memory('SPIRAM',0,len(payload))==payload
        # Audio uses canonical source state and the input/output fixture regions.
        guard_regions=((len(payload),0x10000),(0x10800,0x1b000),(0x1b200,0x1b400),(0x1c180,0x20000))
        guards=[]
        for start,end in guard_regions:
            value=bytes((i*73+(i>>9)+31)&255 for i in range(start,end));write_memory(emu,'SPIRAM',start,value);guards.append((start,value))
        internal_start=symbols['__bss_end']&65535;assert internal_start<0xd1c
        internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000));write_memory(emu,'SRAM',internal_start,internal)
        for index,row in enumerate(scenarios(MPU,rom,primary)):
            if args.limit and index>=args.limit:break
            pc=row['pc'];symbol=FUNCTIONS[pc];events=len(row['feed'])//8;assert events<=64
            feed=row['feed']+bytes([0x97])*(512-len(row['feed']));tail=bytes((i*29+17)&255 for i in range(64*54))
            expected=row['output']+tail[len(row['output']):]
            def prepare_call():
                emu.command(f"RUN_TO {symbols['call_run']//2}");emu.wait()
                write_regions(emu,[('SPIRAM',0x10000,row['before']),('SPIRAM',0x1b000,feed),('SPIRAM',0x1b400,tail),
                 ('SRAM',symbols['bus_state']&65535,row['bus_before']),
                 ('SRAM',symbols['bus_target']&65535,struct.pack('<HI',symbols[symbol]//2,row['end'])+bytes([0,events])),
                 ('SRAM',symbols['call_target']&65535,struct.pack('<HBBBB',symbols['test_audio_bus_call']//2,0,row['argument'],0,0)+bytes(3))])
            def observe():
                emu.command(f"RUN_TO {symbols['call_done']//2}");emu.wait()
                values,registers=read_regions(emu,[('SRAM',symbols['call_status']&65535,1),('SPIRAM',0x10000,2048),
                 ('SRAM',symbols['bus_state']&65535,52),('SPIRAM',0x1b400,64*54),('SPIRAM',0x1b000,512),('SRAM',symbols['bus_io_count']&65535,1)])
                status=values[0][0];assert status==0,(row['name'],'Native status',status)
                actual=values[1];after=row['after']
                assert actual[:0x160]+actual[0x200:]==after[:0x160]+after[0x200:],(row['name'],'CPU effects',[(hex(i),a,b) for i,(a,b) in enumerate(zip(actual,after)) if a!=b and not 0x160<=i<0x200][:16])
                model=values[2];assert model==row['bus_after'],(row['name'],'Final bus',model.hex(),row['bus_after'].hex())
                trace=values[3];assert trace==expected,(row['name'],'Device state/output',[(i,a,b) for i,(a,b) in enumerate(zip(trace,expected)) if a!=b][:20])
                assert values[4]==feed
                assert values[5]==bytes([events])
                assert registers['regs'][1]==0
                return actual,model,trace
            prepare_call()
            if pc not in abi:
                emu.command(f"RUN_TO {symbols[symbol]//2}");emu.wait();old=emu.command('READ_REGS')
                emu.command('STEP_OUT');emu.wait();new=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert old['regs'][r]==new['regs'][r],(symbol,'ABI',r)
                abi.add(pc)
            first=observe();prepare_call();second=observe();assert first==second,(row['name'],'Snapshot replay');replays+=1
            for i in range(events):
                kind=row['feed'][i*8+4]
                if kind==0:statuses.add(row['output'][i*54+1])
            stream_hash.update(row['feed']);state_hash.update(row['before']+row['bus_before']+row['after']+row['bus_after']+row['output'])
            results.append(dict(name=row['name'],function=symbol,source_cycles=row['source_cycles'],device_events=events,source_io_pcs=row['source_io_pcs']));io_count+=events
            if index%100==0:print(f"PASS: closed-loop audio {index+1} ({row['name']}, {events} events)",flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for start,value in guards:assert emu.memory('SPIRAM',start,len(value))==value,('External guard',hex(start))
        actual=emu.memory('SRAM',internal_start,len(internal))
        for address,(a,b) in enumerate(zip(internal,actual),internal_start):assert a==b or 0xd1c<=address<0xe1c or 0xe34<=address<0xed4,('Internal guard',hex(address))
        primary_hash=sha256(b''.join(primary.events)).hexdigest()
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,calls=len(results),device_events=io_count,state_bytes_per_event=52,snapshot_replayed_calls=replays,computed_status_values=sorted(statuses),native_entries_verified=[FUNCTIONS[pc] for pc in sorted(abi)],sources=hashes,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(executable.read_bytes()).hexdigest(),timestamp_feed_sha256=stream_hash.hexdigest(),state_and_output_sha256=state_hash.hexdigest(),primary_command_stream_sha256=primary_hash,external_guard_bytes=len(payload)+sum(len(v) for _,v in guards),cpu_stack_excluded='$0160..$01FF',timestamp_origin='Explicit call schedule; each actual AD/8D/9D device access occurs at its final source instruction cycle. Explicit ticks alternate 29780/29781 clocks; no enclosing NMI timing claim.',production_source_clock_integrated=False,production_device_io_bound=False,waveform_mixer_implemented=False,full_game_rollback_implemented=False,results=results)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: closed-loop audio {len(results)} calls, {io_count} device events, {replays} snapshot replays',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');p.add_argument('--limit',type=int)
    main(p.parse_args())
