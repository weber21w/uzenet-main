#!/usr/bin/env python3
"""Compare read-only tone output controls with unchanged primary channel objects.

Checks effective swept periods, pulse duties and gated envelope volumes,
triangle period/advancement and unmodified noise codes after clocked bus
operations. This exports logical controls, not DDS steps or mixed samples.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
from apu_tone_live import TonePrimary
from check_apu_control import prepare
from check_apu_bus import groups as counter_groups
from check_apu_tone_bus import control_groups
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


class ControlPrimary(TonePrimary):
    def command(self,kind,address=0,value=0,cycles=0):
        packet=struct.pack('<BHBH',kind,address,value,cycles);self.events.append(packet)
        self.process.stdin.write(packet);self.process.stdin.flush()
        result=self.process.stdout.read(87)
        assert len(result)==87,('Primary control reference terminated',self.process.poll())
        self.output=result;return result
    def state(self):return self.output[4:52]+struct.pack('<I',self.time)+self.output[52:73]
    def controls(self):return self.output[73:]


def compile_reference(directory):
    prepare(directory);target=directory/'reference-live'
    subprocess.run(['g++','-std=c++17','-O2','-I',str(ROOT/'tests/apu_control_reference'),
        '-I',str(ROOT/'data/reference-apu-control/sources'),'-I',str(ROOT/'data/reference-apu/sources'),
        '-I',str(directory/'include'),'-I',str(ROOT/'tests/apu_reference'),
        str(ROOT/'tests/apu_tone_controls_reference.cpp'),'-o',str(target)],check=True)
    return target


def fixture_text():
    text=(ROOT/'tests/apu_bus_fixture.S').read_text().replace('"../src/apu_bus.h"',
        '"'+str(ROOT/'src/apu_tone_bus.h')+'"\n#include "'+str(ROOT/'src/apu_tone_controls.h')+'"')
    text=text.replace('SPY_APU_BUS_BYTES','SPY_TONE_BUS_BYTES').replace('spy_apu_bus_','spy_tone_bus_')
    text=text.replace('    brne call_failed','    breq .Lvalid_kind\n    rjmp call_failed\n.Lvalid_kind:')
    text=text.replace('output_buffer: .skip 32*(4+SPY_TONE_BUS_BYTES)',
        'output_buffer: .skip 32*(4+SPY_TONE_BUS_BYTES+SPY_CONTROLS_BYTES)\n'
        '.global control_buffer,control_guard\ncontrol_buffer: .skip SPY_CONTROLS_BYTES\ncontrol_guard: .skip 16')
    # Save the bus response before calling the read-only output serializer.
    # Its entire source state is then copied, so a mutation fails comparison.
    text=text.replace('.Lhalf:\n    st Z+,r19', '''.Lhalf:
    st Z+,r19
    push r30
    push r31
    ldi r24,lo8(bus_state)
    ldi r25,hi8(bus_state)
    ldi r22,lo8(control_buffer)
    ldi r23,hi8(control_buffer)
    call spy_tone_bus_controls
    pop r31
    pop r30''')
    text=text.replace('    movw r6,r30\n    dec r5', '''    ldi r26,lo8(control_buffer)
    ldi r27,hi8(control_buffer)
    ldi r18,SPY_CONTROLS_BYTES
.Lcontrol_copy:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lcontrol_copy
    movw r6,r30
    dec r5''')
    return text


def main(args):
    directory=ROOT/'data/tests/tone-controls';directory.mkdir(parents=True,exist_ok=True)
    reference=compile_reference(directory);fixture=directory/'fixture.S';write_if_changed(fixture,fixture_text())
    sources=('src/apu_tone_controls.S','src/apu_tone_bus.S','src/apu_model.S','src/apu_envelope.S',
        'src/apu_sweep.S','src/apu_triangle.S',str(fixture.relative_to(ROOT)))
    paths=(*sources,'tests/apu_tone_controls_reference.cpp','tests/apu_bus_fixture.S',
        'tools/check_tone_controls.py','tools/check_apu_tone_bus.py','tools/check_apu_bus.py',
        'tools/check_apu_control.py','tools/apu_tone_live.py','tools/apu_live.py','tools/apu_model_vectors.py',
        'src/apu_tone_controls.h','src/apu_tone_bus.h','src/apu_bus.h','src/apu_model.h',
        'src/apu_envelope.h','src/apu_sweep.h','src/apu_triangle.h','src/source_abi.h',
        *(str(p.relative_to(ROOT)) for base in ('tests/apu_control_reference','tests/apu_reference',
            'data/reference-apu-control/sources','data/reference-apu/sources',str((directory/'include').relative_to(ROOT)))
            for p in sorted((ROOT/base).rglob('*')) if p.is_file()))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'tone-controls',sources)
    scenarios=counter_groups();scenarios[0][1].extend(control_groups())
    if args.limit:scenarios=[(None,scenarios[0][1][:args.limit])]
    results=[];replays=errors=0;records=[];abi=set()
    a=lambda name:symbols[name]&65535
    with ControlPrimary(reference) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('call_ready');guard=bytes((i*73+19)&255 for i in range(16))
        for name in ('bus_guard','control_guard'):write_memory(emu,'SRAM',a(name),guard)
        internal_start=a('__bss_end');internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000))
        write_memory(emu,'SRAM',internal_start,internal)
        state=bytes(73)
        for origin,rows in scenarios:
            if origin is not None:
                primary.reset();primary.time=origin;state=primary.state();write_memory(emu,'SRAM',a('bus_state'),state)
            expected=[]
            for name,p,c in rows:
                before=state;kind,address,value,time=struct.unpack('<BHBI',p)
                if c is not None:
                    reference_kind,reference_address,reference_value,cycles=struct.unpack('<BHBH',c)
                    output=primary.command(reference_kind,reference_address,reference_value,cycles)
                    if reference_kind==0:primary.time=0
                    elif reference_kind==3:primary.time=time
                    state=primary.state();header=output[:4]
                else:
                    unsupported=(kind==2 and address!=0x4015) or (kind==1 and
                        (address not in (*range(0x4000,0x4014),0x4015,0x4017) or address==0x4015 and value&16))
                    header=bytes([2 if unsupported else 3,0,0,0]);errors+=1
                expected.append(header+state+primary.controls());records.append(before+p+expected[-1])
            for start in range(0,len(rows),32):
                batch=rows[start:start+32]
                if results:stop('call_run')
                snapshot=emu.memory('SRAM',a('bus_state'),73)
                write_memory(emu,'SRAM',a('command_count'),bytes([len(batch)]))
                write_memory(emu,'SRAM',a('command_buffer'),b''.join(p for _,p,_ in batch))
                tail=bytes((i*29+67)&255 for i in range(32*91));write_memory(emu,'SRAM',a('output_buffer'),tail)
                if not results:
                    for name in ('spy_tone_bus_reset','spy_tone_bus_controls','spy_tone_bus_write','spy_tone_bus_read','spy_tone_bus_sync'):
                        stop(name);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                        for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(name,'ABI',r)
                        assert after['regs'][1]==0;abi.add(name)
                stop('call_done');actual=emu.memory('SRAM',a('output_buffer'),32*91)
                for i,(name,p,_) in enumerate(batch):
                    current=actual[i*91:(i+1)*91];gold=expected[start+i]
                    assert current==gold,(name,p.hex(),[(j,x,y) for j,(x,y) in enumerate(zip(current,gold)) if x!=y][:20])
                assert actual[len(batch)*91:]==tail[len(batch)*91:]
                for name in ('bus_guard','control_guard'):assert emu.memory('SRAM',a(name),16)==guard
                stop('call_run');write_memory(emu,'SRAM',a('bus_state'),snapshot);write_memory(emu,'SRAM',a('output_buffer'),tail)
                stop('call_done');assert emu.memory('SRAM',a('output_buffer'),32*91)==actual,('Control snapshot replay',start)
                for name in ('bus_guard','control_guard'):assert emu.memory('SRAM',a(name),16)==guard
                assert emu.command('READ_REGS')['regs'][1]==0
                replays+=1;results.extend(name for name,_,_ in batch)
                if start%1024==0:print(f'PASS: tone controls {start+len(batch)}/{len(rows)} ({batch[-1][0]})',flush=True)
        assert emu.memory('SRAM',internal_start,len(internal))==internal
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    archive=b''.join(records);write_if_changed(directory/('quick-records.bin' if args.limit else 'records.bin'),archive)
    report=dict(passed=True,scope=__doc__,operations=len(results),snapshot_replay_batches=replays,
        atomic_error_queries=errors,tone_state_bytes=73,control_output_bytes=14,record_bytes=172,
        sources=hashes,abi_entries=sorted(abi),fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),
        reference_executable_sha256=sha256(reference.read_bytes()).hexdigest(),record_archive_sha256=sha256(archive).hexdigest(),
        source_frame_clock_controls_bound=True,control_query_read_only=True,control_query_has_no_io=True,
        dds_frontend_implemented=False,waveform_output_integrated=False,production_gameplay_integrated=False,results=results)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: tone output controls {len(results)} operations, {replays} replay batches',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);main(p.parse_args())
