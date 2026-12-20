#!/usr/bin/env python3
"""Check timestamped AVR counter bus, including atomic errors and clock wrap.

The existing unchanged primary Mesen executable supplies counter outcomes.
This checks caller-provided timestamps, not production source cycle accounting.
"""
import argparse
from hashlib import sha256
import json
import struct
import subprocess
from apu_model_vectors import cases
from check_fat import build,write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed


def packet(kind,address=0,value=0,time=0):return struct.pack('<BHBI',kind,address,value,time)
def core(kind,address=0,value=0,cycles=0):return struct.pack('<BHBH',kind,address,value,cycles)

def groups():
    rows=[];time=0
    for name,p in cases():
        if not name.startswith(('abi/','enable-','frame-','mixed-','unsupported-')):continue
        kind,address,value,delta=struct.unpack('<BHBH',p)
        if kind==0:time=0
        elif kind==3:time=(time+delta)&0xffffffff
        rows.append((name,packet(kind,0x4015 if kind==2 else address,value,time),p))
    def add(name,kind,address=0,value=0,t=0,reference=None):rows.append((name,packet(kind,address,value,t),reference))
    add('time/reset',0,reference=core(0));add('time/max',3,t=65535,reference=core(3,cycles=65535))
    add('time/carry',3,t=65536,reference=core(3,cycles=1))
    for kind in (1,2,3):add(f'time/backward-{kind}',kind,0x4015,t=65535)
    add('time/gap',3,t=131072)
    add('time/write-gap',1,0x4003,0x18,131072)
    add('time/read-gap',2,0x4015,t=131072)
    for address in (0,0x2000,0x4000,0x4014,0x4016,0xffff):add(f'read-unsupported-{address}',2,address,t=131072)
    add('write-unsupported-precedence',1,0x4015,16,131072)
    add('time/resume-sync',3,t=65537,reference=core(3,cycles=1))
    add('time/resume',2,0x4015,t=65537,reference=core(2))
    wrap=[('wrap/max',packet(3,time=0xffffffff),core(3,cycles=255)),
          ('wrap/zero',packet(3,time=0),core(3,cycles=1)),
          ('wrap/write',packet(1,0x4017,0x80,0),core(1,0x4017,0x80)),
          ('wrap/one',packet(3,time=1),core(3,cycles=1)),
          ('wrap/read',packet(2,0x4015,0x20,1),core(2,value=0x20)),
          ('wrap/settle',packet(3,time=0x100),core(3,cycles=255))]
    return [(None,rows),(0xffffff00,wrap)]


def main(args):
    directory=ROOT/'data/tests/apu-bus';directory.mkdir(parents=True,exist_ok=True)
    old=json.loads((ROOT/'data/tests/apu-model/report.json').read_text())
    assert old['passed']
    for p,v in old['sources'].items():assert sha256((ROOT/p).read_bytes()).hexdigest()==v,p
    reference=ROOT/'data/tests/apu-model/reference'
    assert sha256(reference.read_bytes()).hexdigest()==old['reference_executable_sha256']
    scenarios=groups()
    if args.limit:scenarios=[(None,scenarios[0][1][:args.limit])]
    # Build one uninterrupted primary stream; error-only bus calls deliberately
    # leave the reference model untouched. A wrap fixture rebases by an even
    # multiple of CPU clocks, preserving the reference's global parity.
    commands=[]
    for origin,rows in scenarios:
        if origin is not None:commands.append(core(0))
        commands.extend(p for _,_,p in rows if p is not None)
    raw=b''.join(commands);gold=subprocess.run([str(reference)],input=raw,stdout=subprocess.PIPE,check=True).stdout
    assert len(gold)==len(commands)*52
    paths=('src/apu_bus.S','src/apu_bus.h','src/apu_model.S','src/apu_model.h','src/source_abi.h','tests/apu_bus_fixture.S','tools/check_apu_bus.py','tools/apu_model_vectors.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'apu-bus',('src/apu_bus.S','src/apu_model.S','tests/apu_bus_fixture.S'))
    cursor=0;abi=set();results=[];replays=0;errors=0;records=[]
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        emu.command(f"RUN_TO {symbols['call_ready']//2}");emu.wait()
        guard=bytes((i*73+19)&255 for i in range(16));write_memory(emu,'SRAM',symbols['bus_guard']&65535,guard)
        for origin,rows in scenarios:
            state=bytes(52)
            if origin is not None:
                seed=gold[cursor*52:(cursor+1)*52];cursor+=1
                state=seed[4:]+struct.pack('<I',origin)
                write_memory(emu,'SRAM',symbols['bus_state']&65535,state)
            expected=[]
            for name,p,c in rows:
                before=state
                kind,address,value,time=struct.unpack('<BHBI',p)
                if c is not None:
                    output=gold[cursor*52:(cursor+1)*52];cursor+=1
                    state=output[4:]+struct.pack('<I',time)
                    expected.append(output[:4]+state)
                else:
                    unsupported=(kind==2 and address!=0x4015) or (kind==1 and (address not in (*range(0x4000,0x4014),0x4015,0x4017) or address==0x4015 and value&16))
                    expected.append(bytes([2 if unsupported else 3,0,0,0])+state);errors+=1
                records.append(before+p+expected[-1])
            for start in range(0,len(rows),32):
                batch=rows[start:start+32]
                if results:emu.command(f"RUN_TO {symbols['call_run']//2}");emu.wait()
                snapshot=emu.memory('SRAM',symbols['bus_state']&65535,52)
                write_memory(emu,'SRAM',symbols['command_count']&65535,bytes([len(batch)]))
                write_memory(emu,'SRAM',symbols['command_buffer']&65535,b''.join(p for _,p,_ in batch))
                tail=bytes((i*29+67)&255 for i in range(32*56));write_memory(emu,'SRAM',symbols['output_buffer']&65535,tail)
                if not results:
                    for name in ('spy_apu_bus_reset','spy_apu_bus_write','spy_apu_bus_read','spy_apu_bus_sync'):
                        emu.command(f"RUN_TO {symbols[name]//2}");emu.wait();before=emu.command('READ_REGS')
                        emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                        for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(name,'ABI',r)
                        assert after['regs'][1]==0;abi.add(name)
                emu.command(f"RUN_TO {symbols['call_done']//2}");emu.wait()
                actual=emu.memory('SRAM',symbols['output_buffer']&65535,32*56)
                for i,(name,_,_) in enumerate(batch):
                    a=actual[i*56:(i+1)*56];e=expected[start+i]
                    assert a==e,(name,[(j,x,y) for j,(x,y) in enumerate(zip(a,e)) if x!=y],a.hex(),e.hex())
                assert actual[len(batch)*56:]==tail[len(batch)*56:]
                assert emu.memory('SRAM',symbols['bus_guard']&65535,16)==guard
                emu.command(f"RUN_TO {symbols['call_run']//2}");emu.wait()
                write_memory(emu,'SRAM',symbols['bus_state']&65535,snapshot);write_memory(emu,'SRAM',symbols['output_buffer']&65535,tail)
                emu.command(f"RUN_TO {symbols['call_done']//2}");emu.wait()
                assert emu.memory('SRAM',symbols['output_buffer']&65535,32*56)==actual,('Replay',start)
                assert emu.memory('SRAM',symbols['bus_guard']&65535,16)==guard
                assert emu.command('READ_REGS')['regs'][1]==0
                replays+=1;results.extend(name for name,_,_ in batch)
                if start%1024==0 or start+len(batch)==len(rows):print(f'PASS: APU bus {start+len(batch)}/{len(rows)} ({batch[-1][0]})',flush=True)
    assert cursor*52==len(gold)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    archive=b''.join(records);rejected=[r[60] for r in records if r[60]]
    report=dict(passed=True,scope=__doc__,operations=len(results),snapshot_replay_batches=replays,additional_atomic_error_checks=errors,rejected_operations=len(rejected),timestamp_error_checks=rejected.count(3),unsupported_access_checks=rejected.count(2),state_bytes=52,sources=hashes,abi_entries=sorted(abi),fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),primary_report_sha256=sha256((ROOT/'data/tests/apu-model/report.json').read_bytes()).hexdigest(),primary_stream_sha256=sha256(raw).hexdigest(),primary_output_sha256=sha256(gold).hexdigest(),record_archive_sha256=sha256(archive).hexdigest(),record_bytes=116,production_source_clock_integrated=False,results=results)
    write_if_changed(directory/('quick-records.bin' if args.limit else 'records.bin'),archive)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int)
    main(p.parse_args())
