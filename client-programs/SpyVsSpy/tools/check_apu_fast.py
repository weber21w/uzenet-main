#!/usr/bin/env python3
"""Compare native status/length/frame counters with unchanged pinned Mesen code.

The host compiles original reference headers. Its stubs omit waveform/CPU IRQ
plumbing; all tested length/frame-counter operations execute the original code.
DMC enable and waveform synthesis are outside this status-counter core.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from apu_model_vectors import cases
from check_fat import build,write_memory
from emulator import Emulator
from prepare_apu_reference import prepare
from rom import ROOT,write_if_changed


def main(args):
    primary=prepare();directory=ROOT/'data/tests/apu-fast';directory.mkdir(parents=True,exist_ok=True)
    cpp=directory/'reference'
    subprocess.run(['g++','-std=c++17','-O2','-I',str(ROOT/'tests/apu_reference'),'-I',str(primary),str(ROOT/'tests/apu_reference/reference.cpp'),'-o',str(cpp)],check=True)
    rows=cases()
    if args.limit:rows=rows[:args.limit]
    raw=b''.join(packet for label,packet in rows)
    expected=subprocess.run([str(cpp)],input=raw,stdout=subprocess.PIPE,check=True).stdout
    assert len(expected)==len(rows)*52
    sources=('src/apu_model.S','src/apu_fast.S','tests/apu_model_fixture.S')
    paths=(*sources,'src/source_abi.h','src/apu_model.h','tools/apu_model_vectors.py','tools/check_apu_fast.py',
           'tools/prepare_apu_reference.py',*(str(p.relative_to(ROOT)) for p in (ROOT/'tests/apu_reference').rglob('*') if p.is_file()),
           'data/reference-apu/sources.json',*(str(p.relative_to(ROOT)) for p in primary.glob('*') if p.name in ('ApuFrameCounter.h','ApuLengthCounter.h','Mesen-LICENSE')))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'apu-fast',sources,('-Wl,--wrap=spy_apu_advance',))
    abi=set();results=[];replays=0
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        emu.command(f"RUN_TO {symbols['call_ready']//2}");emu.wait()
        guard=bytes((i*73+19)&255 for i in range(16))
        write_memory(emu,'SRAM',symbols['model_guard']&4095,guard)
        for start in range(0,len(rows),64):
            batch=rows[start:start+64]
            if start:emu.command(f"RUN_TO {symbols['call_run']//2}");emu.wait()
            snapshot=emu.memory('SRAM',symbols['model_state']&4095,48)
            write_memory(emu,'SRAM',symbols['command_count']&4095,bytes([len(batch)]))
            write_memory(emu,'SRAM',symbols['command_buffer']&4095,b''.join(p for _,p in batch))
            tail=bytes((i*29+67)&255 for i in range(64*52))
            write_memory(emu,'SRAM',symbols['output_buffer']&4095,tail)
            if start==0:
                for kind,name in enumerate(('spy_apu_reset','spy_apu_write','spy_apu_status','__wrap_spy_apu_advance')):
                    if kind>=len(batch):break
                    emu.command(f"RUN_TO {symbols[name]//2}");emu.wait();old=emu.command('READ_REGS')
                    emu.command('STEP_OUT');emu.wait();new=emu.command('READ_REGS')
                    for r in (*range(2,18),28,29):assert old['regs'][r]==new['regs'][r],(name,'ABI',r)
                    assert new['regs'][1]==0;abi.add(name)
            emu.command(f"RUN_TO {symbols['call_done']//2}");emu.wait()
            actual=emu.memory('SRAM',symbols['output_buffer']&4095,64*52)
            for i,(label,packet) in enumerate(batch):
                a=actual[i*52:(i+1)*52];e=expected[(start+i)*52:(start+i+1)*52]
                assert a==e,(label,'Native/reference',a.hex(),e.hex(),[(j,x,y) for j,(x,y) in enumerate(zip(a,e)) if x!=y])
            assert actual[len(batch)*52:]==tail[len(batch)*52:],'Output tail guard'
            assert emu.memory('SRAM',symbols['model_guard']&4095,16)==guard,'State guard'
            # Rewind only serialized model state. The emulator's physical CPU
            # clock and registers continue forward; device results must repeat.
            emu.command(f"RUN_TO {symbols['call_run']//2}");emu.wait()
            write_memory(emu,'SRAM',symbols['model_state']&4095,snapshot)
            write_memory(emu,'SRAM',symbols['output_buffer']&4095,tail)
            emu.command(f"RUN_TO {symbols['call_done']//2}");emu.wait()
            assert emu.memory('SRAM',symbols['output_buffer']&4095,64*52)==actual,('Snapshot replay',start)
            assert emu.memory('SRAM',symbols['model_guard']&4095,16)==guard,'Replay state guard'
            assert emu.command('READ_REGS')['regs'][1]==0
            replays+=1
            results.extend(label for label,_ in batch)
            if start%1024==0 or start+len(batch)==len(rows):print(f'PASS: APU model {start+len(batch)}/{len(rows)} ({batch[-1][0]})',flush=True)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report={'passed':True,'scope':__doc__,'operations':len(rows),'state_bytes_per_operation':48,'snapshot_replay_batches':replays,
        'native_operations_including_replay':len(rows)*2,
        'unsupported_operation_policy_checks':sum(expected[i*52]==2 for i in range(len(rows))),
        'sources':hashes,'abi_entries':sorted(abi),'fixture_elf_sha256':sha256(elf.read_bytes()).hexdigest(),
        'reference_executable_sha256':sha256(cpp.read_bytes()).hexdigest(),'event_stream_sha256':sha256(raw).hexdigest(),
        'expected_stream_sha256':sha256(expected).hexdigest(),'reference_source':'Pinned Mesen2 original ApuFrameCounter/ApuLengthCounter headers',
        'cycle_origin':'Power-reset frame state including pending 3-cycle reset; source CPU boot/NMI scheduling is not integrated.',
        'mesen_irq_export':'Deferred IRQ clear normalized to an elapsed deadline for state comparison without changing reference behavior.',
        'production_gameplay_integrated':False,'waveform_mixer_implemented':False,'results':results}
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int)
    main(p.parse_args())
