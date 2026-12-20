#!/usr/bin/env python3
"""Compare timed native player work through autonomous NMIs against the ROM.

Seeded phase and initial source/device state are inputs. Source instruction
order, cycles, A, phase-derived entry, NMI bus times and elapsed duration are
outputs. This qualifies selected player input/overlap routines, not live
gameplay, power-on synchronization or active raster/SPI scheduling.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import sys
from apu_live import Primary
from check_audio_bus import read_regions,write_regions
from check_fat import build,write_memory
from check_phase_work import Bus,Phase
from check_source_phase import packet
from generate_timed_players import generate,ENTRIES
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed
from timed_players_vectors import cases
import check_nmi


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def original(MPU,rom,primary,exe,index,spec):
    label,entry,actor,before=spec;rng=random.Random(0xf13ce050+index)
    primary.reset();start=0xfffffff0 if index%7==0 else 0;primary.time=start
    device=bytes([0x88,0,0,0,0,0,0,0])+primary.state()
    scan,dot=(241,0) if index%4==0 else (240,340-(index//4%110)*3)
    phase_initial=packet(scan=scan,dot=dot,frame=2+(index&1),ctrl=0x88,mask=0x1e,
        alignment=index%4,time=start,cycles=0)[:27];phase=Phase(exe,phase_initial)
    video=bytes(2080)+bytes([0x1e,0,0,0])+rng.randbytes(256)
    bus=Bus(rom,before,video,device,primary,start,phase=phase);cpu=MPU(memory=bus,pc=entry);bus.cpu=cpu
    source_a=index*29&255;source_y=1 if entry==0xe075 and actor==32 else index*17&255
    if entry==0xe075:source_y=actor//32 # This actor helper's Y selects $E6/$E7.
    cpu.a=source_a;cpu.x=actor;cpu.y=source_y;cpu.p=0x20|(index&1);cpu.sp=0xfd;bus[0x1fe:0x200]=[255,0x6f]
    work=[];pcs=set();branches=set();events=0;handler_steps=0;selected=0;handler_pcs=set()
    try:
        while cpu.pc!=0x7000:
            pc=cpu.pc;prior=cpu.processorCycles;bus.pc=pc;cpu.step();cycles=cpu.processorCycles-prior
            assert len(work)<2048
            phase.sync((start+cpu.processorCycles)&0xffffffff)
            work.append(struct.pack('<HBBI',pc,cycles,cpu.a,(start+cpu.processorCycles)&0xffffffff));pcs.add(pc)
            opcode=rom.prg[pc-0x8000]
            if opcode in (0xf0,0xd0,0x30):branches.add((pc,cpu.pc!=pc+2))
            while phase.state[22]:
                selected=next((b for b in check_nmi.PRIORITY if bus[7]&b),0)
                phase.command(0,4);cpu.nmi();events+=1;assert events<=4
                saved_pc=bus[0x100+((cpu.sp+2)&255)]|(bus[0x100+((cpu.sp+3)&255)]<<8)
                while True:
                    bus.pc=cpu.pc;handler_pcs.add(cpu.pc);cpu.step();handler_steps+=1
                    phase.sync((start+cpu.processorCycles)&0xffffffff)
                    assert not phase.state[22],('nested source NMI outside qualification',label)
                    if cpu.pc==saved_pc:break
                primary.sync((start+cpu.processorCycles)&0xffffffff)
        picture=bytes(bus.nametables)+bytes(bus.palette)+bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([selected])+bus.oam
        return dict(label=label,entry=entry,actor=actor,before=before,video=video,device=device,phase_before=phase_initial,
            after=bytes(bus[:2048]),video_after=picture,device_after=bus.device(),phase_after=phase.state,
            start=start,end=(start+cpu.processorCycles)&0xffffffff,events=events,handler_steps=handler_steps,
            feed=b''.join(raw+struct.pack('<H',pc) for raw,pc in zip(bus.io,bus.pcs)),work=b''.join(work),
            inputs=bytes([source_a,actor,source_y,index&1]),registers=(cpu.a,cpu.x,cpu.y,cpu.p&1,bool(cpu.p&2),bool(cpu.p&128)),
            pcs=pcs,branches=branches,handler_pcs=handler_pcs,last_pc=pc)
    finally:phase.close()


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    generated=generate(MPU);base_dir=ROOT/'data/tests/source-nmi';base=json.loads((base_dir/'fixture.json').read_text())
    for p,digest in base['inputs'].items():assert h(p)==digest,p
    phase_path=ROOT/'data/tests/source-phase/report.json';phase_report=json.loads(phase_path.read_text());assert phase_report['passed']
    for p,digest in phase_report['sources'].items():assert h(ROOT/p)==digest,p
    sources=tuple(p for p in base['signature']['sources'] if p!='tests/source_nmi_fixture.S')+(
        'src/source_phase.S','src/source_phase_bridge.S','src/source_phase_work.S',str(generated.relative_to(ROOT)),
        'tests/timed_players_fixture.S')
    names={pc:f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()}
    flags=('-DSPY_BANKED_STATE=1','-I../src','-I../tests',
        '-Wl,-Tdata=0x800900,--wrap=spy_source_io_time,--wrap=spy_source_clock_advance,--wrap=spy_timed_nmi_cpu_read,--wrap=spy_timed_nmi_cpu_write,--wrap=spy_timed_nmi_abort,--wrap=spy_timed_nmi_apply_8066,--wrap=spy_work_instruction',
        '-Wl,'+','.join('--undefined='+n for n in ('test_timed_players',*names.values())))
    elf,symbols=build(args,'timed-players',sources,flags);d=elf.parent;a=lambda n:symbols[n]&65535
    inputs=dict(base['inputs'])
    for p in (*sources,'src/source_phase.h','src/timed_players.h','tests/source_phase_live_fixture.S',
              'tools/check_timed_players.py','tools/timed_players_vectors.py','tools/generate_timed_players.py',
              'tools/check_phase_work.py','data/native/timed-players/manifest.json','data/reference-source-phase/methods.inc'):
        inputs[str((ROOT/p).resolve())]=h(ROOT/p)
    rows=list(cases())
    if args.match:rows=[r for r in rows if args.match in r[0]]
    if args.limit:rows=rows[:args.limit]
    rom=Rom.read(source_rom());results=[];digest=sha256();trace_digest=sha256();abi=set();replays=0;pcs=set();branches=set();work_cycles=0;edges=[]
    with Primary(base_dir/'reference-live') as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0')
        assert a('__bss_end')<0xd1c and a('spy_oam')==0xd1c and a('spy_line_admission')==0xe34
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();guards=[]
        for lo,hi in ((len(payload),0x10000),(0x14800,0x15000),(0x15924,0x1b000)):
            raw=bytes((i*73+(i>>9)+31)&255 for i in range(lo,hi));write_memory(emu,'SPIRAM',lo,raw);guards.append((lo,raw))
        internal=[]
        for lo,hi in ((a('__bss_end'),0xd1c),(0xe1c,0xe34),(0xed4,0x1000)):
            raw=bytes((i*29+53)&255 for i in range(lo,hi));write_memory(emu,'SRAM',lo,raw);internal.append((lo,raw))
        for index,spec in enumerate(rows):
            row=original(MPU,rom,primary,ROOT/'data/reference-source-phase/reference',index,spec);target=names[row['entry']]
            def setup(clear_context=True):
                stop('call_run');regions=[('SPIRAM',0x10000,row['before']),('SPIRAM',0x15000,row['video']),
                    ('SRAM',a('spy_device_context'),row['device']),('SRAM',a('spy_source_clock_context'),struct.pack('<IIBBH',row['start'],0,0,0,0)),
                    ('SRAM',a('spy_timed_nmi_context'),bytes(5)),('SRAM',a('spy_timed_ppu_high'),bytes(13)),
                    ('SRAM',a('spy_source_phase_context'),row['phase_before']+bytes(2)),('SRAM',a('phase_live_events'),bytes(2)),
                    ('SRAM',a('players_target'),struct.pack('<H',symbols[target]//2)+row['inputs']+bytes(7)),
                    ('SRAM',a('snmi_count'),bytes(12)),('SRAM',a('call_target'),struct.pack('<H',symbols['test_timed_players']//2)+bytes(7))]
                if clear_context:regions.append(('SRAM',a('spy_timed_players_context'),bytes(3)))
                write_regions(emu,regions)
            setup()
            if target not in abi:
                stop(target);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(target,'ABI',r)
                assert after['regs'][1]==0;abi.add(target)
            def observe():
                stop('call_done');vals,regs=read_regions(emu,[('SRAM',a('call_status'),1),('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),
                    ('SRAM',a('spy_device_context'),60),('SRAM',a('spy_source_clock_context'),12),('SRAM',a('spy_source_phase_context'),29),
                    ('SRAM',a('phase_live_events'),2),('SRAM',a('snmi_count'),2),('SPIRAM',0x1b000,len(row['feed'])),
                    ('SRAM',a('players_results'),5),('SRAM',a('players_work_count'),2),('SPIRAM',0x10800,len(row['work'])),
                    ('SRAM',a('spy_timed_players_context'),3)])
                assert vals[0]==b'\0',(index,row['label'],'status',vals[0])
                expected=row['after'];assert vals[1][:0x160]+vals[1][0x200:]==expected[:0x160]+expected[0x200:],(index,row['label'],'RAM',[(i,x,y) for i,(x,y) in enumerate(zip(vals[1],expected)) if x!=y and (i<0x160 or i>=0x200)][:12])
                assert vals[2]==row['video_after'] and vals[3]==row['device_after'],(index,row['label'],'video/devices')
                assert vals[4]==struct.pack('<IIBBH',row['end'],0,0,0,row['last_pc']),(index,row['label'],'source clock')
                assert vals[5]==row['phase_after']+bytes(2),(index,row['label'],'phase')
                assert int.from_bytes(vals[6],'little')==row['events'] and int.from_bytes(vals[7],'little')==len(row['feed'])//10
                assert vals[8]==row['feed'],(index,row['label'],'NMI bus timestamps')
                a_out,x_out,y_out,c_out,nz=vals[9];assert (a_out,x_out,y_out,c_out,nz==0,bool(nz&128))==row['registers'],(index,row['label'],'source registers',vals[9],row['registers'])
                assert int.from_bytes(vals[10],'little')==len(row['work'])//8
                assert vals[11]==row['work'],(index,row['label'],'instruction timing/A',[(i,x,y) for i,(x,y) in enumerate(zip(vals[11],row['work'])) if x!=y][:24])
                assert vals[12]==bytes(3) and regs['regs'][1]==0
                return b''.join(vals)
            observed=observe()
            if index%127==0:setup();assert observe()==observed;replays+=1
            if index==0:
                # A component error after entering a source callee must unwind
                # the entire native foreground graph, then permit same-process
                # recovery without the host clearing its entry context.
                for kind,status in (('phase-error',2),('trace-overflow',5),('reentry',4)):
                    setup()
                    if kind=='reentry':write_memory(emu,'SRAM',a('spy_timed_players_context'),b'\x34\x12\1')
                    elif kind=='trace-overflow':write_memory(emu,'SRAM',a('players_work_count'),b'\0\x08')
                    else:
                        for _ in range(2):
                            stop('spy_work_instruction');emu.command('STEP_OUT');emu.wait()
                        stop('spy_work_instruction')
                        write_memory(emu,'SRAM',a('spy_source_phase_context')+23,b'\x04')
                    stop('call_done')
                    assert emu.memory('SRAM',a('call_status'),1)==bytes([status]),kind
                    context=emu.memory('SRAM',a('spy_timed_players_context'),3)
                    assert context==(b'\x34\x12\1' if kind=='reentry' else bytes(3)),(kind,context)
                    assert emu.command('READ_REGS')['regs'][1]==0
                    edges.append(kind)
                    if kind!='reentry':
                        setup(clear_context=False);assert observe()==observed
                        edges.append('recovery-after-'+kind)
            digest.update(observed);trace_digest.update(row['work']);pcs.update(row['pcs']);branches.update(row['branches'])
            work_cycles+=sum(rec[1] for rec in struct.iter_unpack('<HBBI',row['work']))
            results.append(dict(name=row['label'],entry=row['entry'],source_cycles=(row['end']-row['start'])&0xffffffff,
                work_instructions=len(row['work'])//8,nmi_events=row['events'],handler_instructions=row['handler_steps']))
            if index%64==0:print('PASS: timed player work',index+1,len(rows),row['label'],'NMIs',row['events'],flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for lo,raw in guards:assert emu.memory('SPIRAM',lo,len(raw))==raw
        for lo,raw in internal:assert emu.memory('SRAM',lo,len(raw))==raw,('SRAM guard',hex(lo))
    for p,digest_wanted in inputs.items():assert h(p)==digest_wanted,p
    if not args.limit and not args.match:
        meta=json.loads((generated.parent/'manifest.json').read_text())
        assert pcs=={r['pc'] for r in meta['source_instructions']},('missing source PCs',sorted({r['pc'] for r in meta['source_instructions']}-pcs))
        wanted={(r['pc'],taken) for r in meta['source_instructions'] if r['mode']=='r' for taken in (False,True)}
        assert branches==wanted,('missing branch outcomes',sorted(wanted-branches))
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),rom_sha256=rom.digest,sources=inputs,
        fixture_elf_sha256=h(elf),phase_report_sha256=h(phase_path),native_nmi_fixture_sha256=h(base_dir/'fixture.json'),
        reference_sha256=h(ROOT/'data/reference-source-phase/reference'),emulator_sha256=h(args.emulator),
        cases=len(rows),snapshot_replays=replays,abi_checked=sorted(abi),results=results,state_digest=digest.hexdigest(),
        instruction_trace_sha256=trace_digest.hexdigest(),source_pcs=sorted(pcs),branch_outcomes=sorted(branches),foreground_cycles=work_cycles,edge_cases=edges,
        foreground_instructions=sum(r['work_instructions'] for r in results),phase_derived_nmi_events=sum(r['nmi_events'] for r in results),
        input_deadlines=False,input_bus_timing=False,input_nmi_duration=False,power_on_sync_qualified=False,
        nested_source_nmi_qualified=False,whole_game_work_covered=False,live_gameplay_integrated=False,physical_irq_qualified=False)
    write_if_changed(d/('quick-report.json' if args.limit or args.match else 'report.json'),json.dumps(report,indent=2)+'\n')
    print('PASS: native timed players',len(rows),'cases;',len(pcs),'source instructions covered',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);p.add_argument('--match');main(p.parse_args())
