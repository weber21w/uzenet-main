#!/usr/bin/env python3
"""Check original inputs through native shared/streaming MUXR field production.

All current source cases must match their complete reference plans exactly,
including safe echoes, partial-row credits and reset flags. The host supplies
only original ROM/CPU/PPU inputs. Preparation is still a cold multi-field pass;
incremental rendering, gameplay timing and complete game integration are open.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from audit_mux_plan import package
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from mux_foreground_format import BASE,CAPACITY
from mux_native_inputs import corpus
from mux_shared_format import plan
from rom import ROOT,write_if_changed

P_BASE,P_BYTES,S_BASE,S_END,S_CACHE = 0x18000,23775,0x1dd00,0x1e623,0x1e000


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    frames,bindings,rom_hash = corpus(args.reference)
    if args.match:frames=[r for r in frames if args.match in r['name']]
    if args.limit:frames=frames[:args.limit]
    assert frames
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/mux_complete_field.S','src/mux_stream_init.S','src/mux_stream_row.S',
        'src/mux_native_field.S','src/mux_dictionary.S','src/mux_foreground.S','src/mux_background_row.S',
        'src/mux_interleave.S','src/sparse_oam_line.S','src/direct_split.S','src/sparse_encode.S',
        'tests/mux_complete_plan_fixture.S',str(kernel))
    elf,syms = build(args,'mux-complete-plan',sources,('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths = (*sources,'src/mux_stream_plan.h','src/mux_plan.h','src/mux_foreground.h','src/sparse_config.h',
        'src/sparse_line.S','src/resident_state.h','src/ppu_config.h','src/storage_config.h','tests/mux_foreground_fixture.S',
        'tools/check_mux_complete_plan.py','tools/mux_native_inputs.py','tools/mux_shared_format.py',
        'tools/mux_format.py','tools/audit_mux_plan.py','tools/direct_frame_format.py','tools/sparse_format.py',
        'tools/check_fat.py','tools/check_sparse.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py',
        'data/storage.inc','data/stream/config.inc','data/sparse/pair-encode.bin','data/SpyVsSpy.dat')
    hashes = {p:h(ROOT/p) for p in paths}
    directory = elf.parent
    run = directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    a = lambda n: syms[n]&65535
    assert a('mux_prepare_workspace')==0x400 and a('mux_prepare_lut')==0xb00
    guards = []
    for symbol,size in (('mux_hot_guard',416),('mux_audio_guard',24)):
        guards.append((a(symbol),bytes((i*37+19)&255 for i in range(size))))
    for start,end in ((a('__bss_end'),0x400),(0x400+278,0x1000)):
        guards.append((start,bytes((i*53+7)&255 for i in range(end-start))))
    results = []
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        for address,data in guards:write_memory(emu,'SRAM',address,data)
        for frame in frames:
            chosen=plan(frame['field']);assert chosen['admitted']
            immutable=chosen['immutable_foreground_cache']
            gold=bytearray(package(frame['field'],chosen));gold[4]=2;gold[54]=int(chosen['refill_bytes']!=0)
            snapshot=(ROOT/frame['snapshot']).read_bytes()
            times=[]
            for replay in range(2):
                stop('mux_prepare_run')
                write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([0,*frame['cpu'][:2],0]))
                write_memory(emu,'SRAM',0x400,bytes([0x67])*278)
                write_memory(emu,'SPIRAM',0x10000,frame['cpu'])
                write_memory(emu,'SPIRAM',0x15000,frame['video'])
                write_memory(emu,'SPIRAM',BASE,bytes([0x97])*CAPACITY)
                write_memory(emu,'SPIRAM',P_BASE,bytes([0xb7])*P_BYTES)
                write_memory(emu,'SPIRAM',S_BASE,bytes([0xd7])*(S_END-S_BASE))
                external=emu.memory('SPIRAM',0,0x20000)
                stop('spy_mux_complete_field')
                emu.commands(f'WRITE_REG R{r} {(r*37+replay*53)&255}' for r in (*range(2,18),28,29))
                before=emu.command('READ_REGS')
                return_pc=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
                if not replay:
                    stop('spy_mux_native_field_publish' if immutable else 'spy_mux_complete_field_publish')
                    pending=emu.memory('SPIRAM',P_BASE,P_BYTES)
                    assert pending[:4]==bytes(4) and pending[4:]==gold[4:],(frame['name'],'Publication order/plan bytes')
                emu.command(f'RUN_TO {return_pc}');emu.wait()
                after=emu.command('READ_REGS')
                assert after['regs'][24]==0 and after['regs'][22] | after['regs'][23]<<8==P_BYTES,frame['name']
                assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
                assert after['sp']==before['sp']+2
                times.append(after['cycle']-before['cycle'])
                stop('mux_prepare_done')
                assert emu.memory('SPIRAM',P_BASE,P_BYTES)==gold
                assert emu.memory('SPIRAM',BASE,len(snapshot))==snapshot
                assert emu.memory('SRAM',a('spy_sparse_oam'),256)==frame['cpu'][0x200:0x300]
                if not immutable:
                    assert emu.memory('SPIRAM',S_CACHE,1571)==chosen['final_cache']
                    state=emu.memory('SPIRAM',S_BASE,32)
                    assert state[:9]==b'MCST\1\xf0\xf0\0\0'
                    assert int.from_bytes(state[11:13],'little')==chosen['refill_bytes']
                    assert int.from_bytes(state[13:15],'little')==chosen['initial_foreground_bytes']
                for address,data in guards:assert emu.memory('SRAM',address,len(data))==data,(frame['name'],hex(address))
                actual=emu.memory('SPIRAM',0,0x20000)
                for start,end in ((0,BASE),(BASE+len(snapshot),P_BASE),(P_BASE+P_BYTES,S_BASE),(S_END,0x20000)):
                    assert actual[start:end]==external[start:end],(frame['name'],hex(start),'SPI bounds')
            assert times[0]==times[1]
            output=directory/'plans'/(frame['name']+'.mux');write_if_changed(output,bytes(gold))
            results.append(dict(name=frame['name'],source=frame['source'],source_sha256=frame['source_sha256'],
                snapshot=frame['snapshot'],snapshot_sha256=frame['snapshot_sha256'],
                plan_file=str(output.relative_to(ROOT)),plan_sha256=h(output),
                immutable_foreground_cache=immutable,initial_foreground_bytes=chosen['initial_foreground_bytes'],
                new_foreground_bytes=chosen['refill_bytes'],native_prepare_cycles=times[0],calls=2))
            print(f"PASS: complete native plan {frame['name']}, {'shared' if immutable else 'streaming'}, {times[0]} clocks",flush=True)
    assert hashes=={p:h(ROOT/p) for p in hashes} and all(h(p)==v for p,v in bindings.items())
    report=dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),cases=len(results),results=results,
        native_calls=2*len(results),shared_cases=sum(r['immutable_foreground_cache'] for r in results),
        streaming_cases=sum(not r['immutable_foreground_cache'] for r in results),host_plans_supplied=False,
        native_streaming_fallback_implemented=True,all_source_inputs_qualified=False,incremental_preparation_implemented=False,
        production_deadline_qualified=False,full_game_fit_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit or args.match else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--match');p.add_argument('--limit',type=int)
    main(p.parse_args())
