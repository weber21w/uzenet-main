#!/usr/bin/env python3
"""Compare resident AI/world and gameplay through autonomous native NMIs.

Diagnostic source-PC fields are zero in the dense release instruction format.
Original PC coverage is retained by the independent host oracle.

Original ROM work runs without injected video waits or shortened fade loops.
Every foreground work and I/O record is checked through counted FNV-1a64
digests, with complete source/device/video/phase state and register results.
Input pin streams are explicit fixtures; physical controller latch latency,
power-on synchronization, raster coexistence and playable gameplay are open.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import shutil
import struct
import subprocess
import sys
from apu_live import Primary
from check_audio_bus import read_regions,write_regions
from check_fat import build,write_memory
from check_phase_work import Bus as PhaseBus,Phase
from check_source_phase import packet
from generate_native_routines import generate,ENTRIES,TABLES
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed
from timed_world_vectors import cases
import check_nmi


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


class Digest:
    def __init__(self):self.value=0xcbf29ce484222325;self.count=0
    def add(self,record):
        for b in record:self.value=((self.value^b)*0x100000001b3)&0xffffffffffffffff
        self.count+=1
    def state(self):return struct.pack('<QI',self.value,self.count)


class Pads:
    def __init__(self,pads,events,start):self.live=bytearray(pads);self.shift=bytearray(4);self.strobe=0;self.index=0;self.events=events;self.start=start
    def io(self,time,kind,addr,value=0):
        delta=(time-self.start)&0xffffffff
        while self.index<len(self.events) and self.events[self.index][0]<=delta:
            self.live[:]=self.events[self.index][1];self.index+=1
        if kind:
            old=self.strobe;self.strobe=value&1
            if old and not self.strobe:self.shift[:]=self.live
            return 0
        if self.strobe:self.shift[:]=self.live
        p=addr-0x4016;v=0x40|(self.shift[p]>>7)|((self.shift[p+2]>>7)<<1)
        for i in (p,p+2):self.shift[i]=(self.shift[i]<<1|1)&255
        return v
    def state(self):return bytes(self.live+self.shift)+bytes([self.strobe,self.index,len(self.events)])


class Bus(PhaseBus):
    def __init__(self,*args,pads,**kwargs):super().__init__(*args,**kwargs);self.pads=pads
    def __getitem__(self,address):
        if isinstance(address,int):
            if address<0x2000:address&=2047
            if address in (0x4016,0x4017):
                time=self.event(0,address,0);return self.pads.io(time,0,address)
        return super().__getitem__(address)
    def __setitem__(self,address,value):
        if isinstance(address,int):
            if address<0x2000:address&=2047
            if address>=0x8000:return
            if address==0x4016:
                time=self.event(1,address,value);self.pads.io(time,1,address,value);return
        super().__setitem__(address,value)


def original(MPU,rom,primary,exe,index,spec):
    rng=random.Random(0x80a6e663+index);primary.reset();start=0xfffffff0 if index%7==0 else 0;primary.time=start
    device=bytes([0x88,0,0,0,0,0,0,0])+primary.state();before=spec['before']
    scan,dot=(241,0) if index%4==0 else (240,340-(index//4%110)*3)
    alignment=index%4
    if 'phase' in spec:scan,dot,alignment=spec['phase']
    phase_initial=packet(scan=scan,dot=dot,frame=2+(index&1),ctrl=0x88,mask=0x1e,alignment=alignment,time=start,cycles=0)[:27]
    phase=Phase(exe,phase_initial);pads=Pads(spec['pads'],spec['events'],start)
    video=spec.get('video',rng.randbytes(2048)+bytes(32)+bytes([0x1e,0,0,0])+rng.randbytes(256))
    bus=Bus(rom,before,video,device,primary,start,phase=phase,pads=pads);cpu=MPU(memory=bus,pc=spec['entry']);bus.cpu=cpu
    cpu.a=spec['a'];cpu.x=spec['x'];cpu.y=spec['y'];cpu.p=0x20|spec['carry'];cpu.sp=0xfd;bus[0x1fe:0x200]=[255,0x6f]
    work=Digest();bus_digest=Digest();pcs=set();branches=set();dispatches=set();events=0;handler_steps=0;selected=0;work_cycles=0;wait_steps=0;nmi_after=[]
    try:
        while cpu.pc!=0x7000:
            pc=cpu.pc;prior=cpu.processorCycles;bus.pc=pc;cpu.step();cycles=cpu.processorCycles-prior
            phase.sync((start+cpu.processorCycles)&0xffffffff)
            work.add(struct.pack('<HBBI',0,cycles,cpu.a,(start+cpu.processorCycles)&0xffffffff));pcs.add(pc);work_cycles+=cycles
            if pc in TABLES:dispatches.add((pc,cpu.pc))
            opcode=rom.prg[pc-0x8000]
            if opcode in (0xf0,0xd0,0x30,0x10,0x90,0xb0):branches.add((pc,cpu.pc!=pc+2))
            if pc in (0x910a,0x8ff2):wait_steps+=1
            assert work.count<2000000,(spec['name'],'reference observation bound',hex(cpu.pc))
            while phase.state[22]:
                nmi_after.append(pc)
                selected=next((b for b in check_nmi.PRIORITY if bus[7]&b),0)
                saved_sp=cpu.sp
                phase.command(0,4);cpu.nmi();events+=1;assert events<4096
                saved_pc=bus[0x100+((cpu.sp+2)&255)]|(bus[0x100+((cpu.sp+3)&255)]<<8)
                while True:
                    bus.pc=cpu.pc;cpu.step();handler_steps+=1;phase.sync((start+cpu.processorCycles)&0xffffffff)
                    assert not phase.state[22],('nested source NMI outside qualification',spec['name'])
                    if cpu.pc==saved_pc and cpu.sp==saved_sp:break
                primary.sync((start+cpu.processorCycles)&0xffffffff)
        if 'expect_nmi_after_pc' in spec:assert nmi_after==[spec['expect_nmi_after_pc']],(spec['name'],nmi_after)
        for raw,bus_pc in zip(bus.io,bus.pcs):bus_digest.add(raw+struct.pack('<H',0))
        picture=bytes(bus.nametables)+bytes(bus.palette)+bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([selected])+bus.oam
        return dict(before=before,video=video,device=device,phase_before=phase_initial,after=bytes(bus[:2048]),video_after=picture,
            device_after=bus.device(),phase_after=phase.state,start=start,end=(start+cpu.processorCycles)&0xffffffff,
            events=events,handler_steps=handler_steps,work=work.state(),bus=bus_digest.state(),work_cycles=work_cycles,
            work_count=work.count,bus_count=bus_digest.count,wait_steps=wait_steps,pads_after=pads.state(),nmi_after=nmi_after,
            registers=(cpu.a,cpu.x,cpu.y,cpu.p&1,bool(cpu.p&2),bool(cpu.p&128)),pcs=pcs,branches=branches,dispatches=dispatches,last_pc=pc)
    finally:phase.close()


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    generated=generate(MPU);base_dir=ROOT/'data/tests/source-nmi';base=json.loads((base_dir/'fixture.json').read_text())
    for p,digest in base['inputs'].items():assert h(p)==digest,p
    phase_path=ROOT/'data/tests/source-phase/report.json';phase_report=json.loads(phase_path.read_text());assert phase_report['passed']
    for p,digest in phase_report['sources'].items():assert h(ROOT/p)==digest,p
    sources=tuple(p for p in base['signature']['sources'] if p not in ('tests/source_nmi_fixture.S','data/native/source-nmi/nmi.S'))+(
        'src/source_phase_lines.S','src/source_fast_bridge.S','src/source_phase_work.S','src/source_mode13_work.S','src/timed_fast_io.S','src/source_bulk_oam.S','src/source_mode13_waits.S','src/native_oam_routine.S','src/native_ppu_routine.S',str(generated.relative_to(ROOT)),
        'tests/timed_native_bulk_fixture.S')
    sources=tuple({'src/source_data.S':'src/mode13_state.S','src/state_cache.S':'src/native_state_cache.S'}.get(p,p) for p in sources)+('src/native_ppu_cache.S','src/apu_fast.S','src/native_dirty.S')
    names={pc:f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()}
    flags=('-DSPY_BULK_TRACE=1','-DSPY_BANKED_STATE=1','-I../src','-I../tests','-Wl,--relax',
        '-Wl,-Tdata=0x800900,--wrap=SpiRamReadU8,--wrap=SpiRamWriteU8,--wrap=SpiRamWriteFrom,--wrap=spy_apu_advance,--wrap=spy_source_io_time,--wrap=spy_source_clock_advance,--wrap=spy_timed_nmi_cpu_read,--wrap=spy_timed_nmi_cpu_write,--wrap=spy_timed_nmi_abort,--wrap=spy_timed_nmi_apply_8066,--wrap=spy_timed_service_instruction',
        '-Wl,'+','.join('--undefined='+n for n in ('test_timed_services',*names.values())))
    inputs=dict(base['inputs'])
    for p in (*sources,'src/mode13_cache.S','src/mode13_ppu.S','src/mode13_dirty.S','src/source_phase.h','src/timed_services.h','src/timed_world.h','tools/dense_mode13_codegen.py','tools/generate_native_routines.py','tests/timed_mode13_bulk_fixture.S','tests/timed_mode13_fixture.S','tests/timed_mode13_services_fixture.S','src/source_phase.S','src/source_phase_bridge.S','tools/check_timed_native.py',
              'tools/timed_world_vectors.py','tools/generate_timed_mode13.py','tools/check_phase_work.py',
              'tools/timed_services_vectors.py','tools/timed_players_vectors.py','tools/player_action_vectors.py','tools/ai_vectors.py','tools/check_ai.py','tools/ai_assets.py','tools/transition_vectors.py','tools/runtime_reference.py',
              'tools/check_player_actions.py','tools/player_assets.py','tools/room_assets.py','tools/world_assets.py',
              'tools/generate_timed_players.py','tools/generate_timed_services.py',
              'data/native/timed-native/manifest.json','data/native/timed-mode13/manifest.json','data/reference-source-phase/methods.inc'):
        inputs[str((ROOT/p).resolve())]=h(ROOT/p)
    # Share one immutable linked image across all suites. Do not replace an
    # ELF witness merely because temporary-object debug names differ on relink.
    d=ROOT/'data/tests/timed-native';manifest=d/'fixture.json';elf=d/'timed-native.elf'
    signature=dict(inputs=inputs,sources=list(sources),flags=list(flags),avr_prefix=args.avr_prefix,
        compiler_sha256=h(shutil.which(args.avr_prefix+'gcc')),packrom_sha256=h(args.packrom))
    valid=False
    if manifest.exists():
        old=json.loads(manifest.read_text());valid=old['signature']==signature and all((d/p).exists() and h(d/p)==digest for p,digest in old['images'].items())
    if valid:
        symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    else:
        elf,symbols=build(args,'timed-native',sources,flags)
        size=subprocess.check_output([args.avr_prefix+'size',str(elf)],text=True).splitlines()[-1].split()
        assert int(size[0])+int(size[1])<=60*1024,('resident flash limit',size)
        write_if_changed(manifest,json.dumps(dict(signature=signature,images={p.name:h(p) for p in (elf,elf.with_suffix('.hex'),elf.with_suffix('.uze'))}),indent=2)+'\n')
    a=lambda n:symbols[n]&65535
    rom=Rom.read(source_rom());rows=list(cases(rom,args.suite))
    if args.match:rows=[r for r in rows if args.match in r['name']]
    if args.limit:rows=rows[:args.limit]
    results=[];digest=sha256();abi=set();replays=0;pcs=set();branches=set();dispatches=set();edges=[]
    with Primary(base_dir/'reference-live') as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/('emulator-'+args.suite)) as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0');emu.command('PROFILE CLEAR');emu.command('PROFILE ON')
        assert a('__bss_end')<0xd1c and a('spy_oam')==0xd1c and a('spy_line_admission')==0xe34
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();guards=[]
        for lo,hi in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x18000),(0x18800,0x20000)):
            raw=bytes((i*73+(i>>9)+31)&255 for i in range(lo,hi));write_memory(emu,'SPIRAM',lo,raw);guards.append((lo,raw))
        internal=[]
        for lo,hi in ((a('__bss_end'),0xd1c),(0xe1c,0xe34),(0xe74,0xeb4),(0xec4,0x1000)):
            raw=bytes((i*29+53)&255 for i in range(lo,hi));write_memory(emu,'SRAM',lo,raw);internal.append((lo,raw))
        for index,spec in enumerate(rows):
            print('Checking timed world',index+1,len(rows),spec['name'],flush=True)
            row=original(MPU,rom,primary,ROOT/'data/reference-source-phase/reference',index,spec);target=names[spec['entry']]
            stream=b''.join(struct.pack('<I',time)+value for time,value in spec['events']);assert len(stream)<=2048
            def setup(clear_context=True):
                stop('call_run');regions=[('SPIRAM',0x10000,row['before']),('SPIRAM',0x15000,row['video']),('SPIRAM',0x18000,stream),
                    ('SRAM',a('spy_device_context'),row['device']),('SRAM',a('spy_source_clock_context'),struct.pack('<IIBBH',row['start'],0,0,0,0)),
                    ('SRAM',a('spy_timed_nmi_context'),bytes(5)),('SRAM',a('spy_timed_ppu_high'),b'\0'),
                    ('SRAM',a('spy_source_phase_context'),row['phase_before']+bytes(2)),
                    ('SRAM',a('service_target'),struct.pack('<H',symbols[target]//2)+bytes([spec['a'],spec['x'],spec['y'],spec['carry']])+bytes(7)),
                    ('SRAM',a('service_work_hash'),Digest().state()+Digest().state()+bytes(10)),
                    ('SRAM',a('service_pad_state'),spec['pads']+bytes(6)+bytes([len(spec['events'])])+struct.pack('<I',row['start'])+bytes(8)),
                    ('SRAM',a('call_target'),struct.pack('<H',symbols['test_timed_services']//2)+bytes(7))]
                if clear_context:regions.append(('SRAM',a('spy_timed_services_context'),bytes(3)))
                write_regions(emu,regions)
            setup()
            if target not in abi:
                stop(target);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(target,'ABI',r)
                assert after['regs'][1]==0;abi.add(target)
            def observe():
                stop('call_done');vals,regs=read_regions(emu,[('SRAM',a('call_status'),1),('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),
                    ('SRAM',a('spy_device_context'),60),('SRAM',a('spy_source_clock_context'),12),('SRAM',a('spy_source_phase_context'),29),
                    ('SRAM',a('service_events'),2),('SRAM',a('service_results'),5),('SRAM',a('service_work_hash'),24),
                    ('SRAM',a('spy_timed_services_context'),3),('SRAM',a('service_pad_state'),11)])
                assert vals[0]==b'\0',(spec['name'],'status',vals[0])
                expected=row['after'];assert vals[1][:0x160]+vals[1][0x200:]==expected[:0x160]+expected[0x200:],(spec['name'],'RAM',[(i,x,y) for i,(x,y) in enumerate(zip(vals[1],expected)) if x!=y and (i<0x160 or i>=0x200)][:12])
                assert vals[2]==row['video_after'],(spec['name'],'video',[(i,x,y) for i,(x,y) in enumerate(zip(vals[2],row['video_after'])) if x!=y][:12])
                assert vals[3]==row['device_after'],(spec['name'],'devices',[(i,a,b) for i,(a,b) in enumerate(zip(vals[3],row['device_after'])) if a!=b],vals[4].hex(),row['end'])
                assert vals[4]==struct.pack('<IIBBH',row['end'],0,0,0,0),(spec['name'],'clock',vals[4].hex(),row['end'])
                assert vals[5]==row['phase_after']+bytes(2),(spec['name'],'phase')
                assert int.from_bytes(vals[6],'little')==row['events'],(spec['name'],'events')
                ao,xo,yo,co,nz=vals[7];assert (ao,xo,yo,co,nz==0,bool(nz&128))==row['registers'],(spec['name'],'registers',vals[7],row['registers'])
                assert vals[8]==row['work']+row['bus'],(spec['name'],'work/bus digest',vals[8].hex(),(row['work']+row['bus']).hex())
                assert vals[9]==bytes(3) and vals[10]==row['pads_after'],(spec['name'],'context/input state',vals[10].hex(),row['pads_after'].hex())
                assert regs['regs'][1]==0;return b''.join(vals)
            observed=observe()
            if index%127==0:setup();assert observe()==observed;replays+=1
            if index==0:
                for kind,status in (('phase-error',2),('unsupported-foreground-io',2),('reentry',4)):
                    setup()
                    if kind=='phase-error':
                        stop('spy_work_instruction');write_memory(emu,'SRAM',a('spy_source_phase_context')+23,b'\4')
                    elif kind=='unsupported-foreground-io':
                        write_memory(emu,'SRAM',a('service_target'),struct.pack('<H',symbols[names[0x8f37]]//2)+bytes([5,0,0,0]))
                        write_memory(emu,'SPIRAM',0x1006c,b'\0\x50')
                    else:write_memory(emu,'SRAM',a('spy_timed_services_context'),b'\x34\x12\1')
                    stop('call_done');assert emu.memory('SRAM',a('call_status'),1)==bytes([status]),kind
                    context=emu.memory('SRAM',a('spy_timed_services_context'),3)
                    assert context==(b'\x34\x12\1' if kind=='reentry' else bytes(3)),(kind,context)
                    assert emu.memory('SRAM',a('spy_phase_operation'),2)==bytes(2),kind
                    assert emu.command('READ_REGS')['regs'][1]==0
                    edges.append(kind)
                    if kind!='reentry':setup(clear_context=False);assert observe()==observed;edges.append('recovery-after-'+kind)
            digest.update(observed);pcs.update(row['pcs']);branches.update(row['branches']);dispatches.update(row['dispatches'])
            results.append(dict(name=spec['name'],entry=spec['entry'],a=spec['a'],source_cycles=(row['end']-row['start'])&0xffffffff,
                work_instructions=row['work_count'],foreground_cycles=row['work_cycles'],nmi_events=row['events'],
                handler_instructions=row['handler_steps'],bus_accesses=row['bus_count'],wait_poll_instructions=row['wait_steps'],nmi_after_pcs=row['nmi_after']))
            print('PASS:',spec['name'],row['work_count'],'instructions,',row['events'],'derived NMIs',flush=True)
        emu.command('PROFILE OFF')
        native_hits={n:emu.command(f'READ_PROFILE {symbols[n]//2} 1')['samples'][0]['hits'] for n in ('spy_native_oam_917a','spy_native_oam_taken','spy_native_oam_fallback','spy_native_ppu_9425','spy_native_ppu_taken')}
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for lo,raw in guards:assert emu.memory('SPIRAM',lo,len(raw))==raw
        for lo,raw in internal:assert emu.memory('SRAM',lo,len(raw))==raw,('SRAM guard',hex(lo))
    for p,wanted in inputs.items():assert h(p)==wanted,p
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,sources=inputs,
        fixture_elf_sha256=h(elf),phase_report_sha256=h(phase_path),native_nmi_fixture_sha256=h(base_dir/'fixture.json'),
        reference_sha256=h(ROOT/'data/reference-source-phase/reference'),emulator_sha256=h(args.emulator),
        cases=len(rows),snapshot_replays=replays,abi_checked=sorted(abi),results=results,state_digest=digest.hexdigest(),
        source_pcs=sorted(pcs),branch_outcomes=sorted(branches),dispatch_targets=sorted(dispatches),edge_cases=edges,
        foreground_instructions=sum(r['work_instructions'] for r in results),phase_derived_nmi_events=sum(r['nmi_events'] for r in results),
        input_deadlines=False,input_bus_timing=False,input_nmi_duration=False,shortened_source_waits=False,
        input_device_scope='explicit logical serial pins with source-clocked change events; physical latch latency not qualified',
        power_on_sync_qualified=False,nested_source_nmi_qualified=False,whole_game_work_covered=False,
        live_gameplay_integrated=False,physical_irq_qualified=False)
    report['native_routine_hits']=native_hits
    report['suite']=args.suite;report['fixture_manifest_sha256']=h(manifest)
    write_if_changed(d/(args.suite+('-quick' if args.limit or args.match else '')+'.json'),json.dumps(report,indent=2)+'\n')
    print('PASS: dense timed',args.suite,len(rows),'cases;',len(pcs),'source instructions covered',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);p.add_argument('--match');p.add_argument('--suite',choices=('services','players','actions','ai','world'),default='world');main(p.parse_args())
