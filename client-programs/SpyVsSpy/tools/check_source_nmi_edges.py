#!/usr/bin/env python3
"""Check native-timed NMI rollover, error unwinding and rejected reentry.

Rollover vectors translate all timestamps by an even modulo-2^32 offset;
elapsed CPU work and DMA parity are unchanged. No timing feed is native input.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from apu_live import Primary
from check_audio_bus import read_regions,write_regions
from check_source_nmi import Bus
from check_fat import write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed
import check_nmi


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    d=ROOT/'data/tests/source-nmi';manifest=json.loads((d/'fixture.json').read_text())
    assert all(h(p)==digest for p,digest in manifest['inputs'].items())
    assert all(h(d/p)==digest for p,digest in manifest['images'].items())
    elf=d/'source-nmi.elf';symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    a=lambda n:symbols[n]&65535;rom=Rom.read(source_rom());check_nmi.Bus=Bus
    results=[];digest=sha256();abi=set()
    with Primary(d/'reference-live') as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/'edges/emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0')
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();guards=[]
        for lo,hi in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x1b000)):
            raw=bytes((i*73+(i>>9)+31)&255 for i in range(lo,hi));write_memory(emu,'SPIRAM',lo,raw);guards.append((lo,raw))
        internal=[]
        for lo,hi in ((a('__bss_end'),0xd1c),(0xe1c,0xe34),(0xed4,0x1000)):
            raw=bytes((i*29+53)&255 for i in range(lo,hi));write_memory(emu,'SRAM',lo,raw);internal.append((lo,raw))
        for index,row in enumerate(check_nmi.scenarios(MPU,rom,primary)):
            if index>=16:break
            for kind in ('wrap','reentry','future-apu-clock','recovery'):
                offset=0xfffffff0 if kind=='wrap' else 0;start=((row['end']-row['source_cycles'])+offset)&0xffffffff
                device=bytearray(row['device']);device[-4:]=struct.pack('<I',(int.from_bytes(device[-4:],'little')+offset)&0xffffffff)
                clock=struct.pack('<IIBBH',start,0,0,0,0);context=bytes(5)
                if kind=='future-apu-clock':device[-4:]=struct.pack('<I',(start+20)&0xffffffff)
                if kind=='reentry':context=bytes.fromhex('341201bc9a')
                stop('call_run')
                inputs=[('SPIRAM',0x10000,row['before']),('SPIRAM',0x15000,row['video']),
                    ('SRAM',a('spy_device_context'),device),('SRAM',a('spy_source_clock_context'),clock),
                    ('SRAM',a('spy_timed_ppu_high'),bytes(13)),
                    ('SRAM',a('call_target'),struct.pack('<H',symbols['spy_timed_nmi_apply_8066']//2)+bytes(7))]
                # Recovery uses the actual context left by the failed call:
                # no saved-SP/active reset, CPU reset or emulator restart.
                if kind!='recovery':inputs.append(('SRAM',a('spy_timed_nmi_context'),context))
                write_regions(emu,inputs)
                stop('spy_timed_nmi_apply_8066');before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(kind,index,'ABI',r)
                assert before['sp']==after['sp']-2 and after['regs'][1]==0,(kind,'native stack return',before['sp'],after['sp'])
                abi.add(kind);stop('call_done')
                vals,_=read_regions(emu,[('SRAM',a('call_status'),1),('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),
                    ('SRAM',a('spy_device_context'),60),('SRAM',a('spy_source_clock_context'),12),
                    ('SRAM',a('spy_timed_nmi_context'),5),('SRAM',a('snmi_count'),2)])
                status={'wrap':0,'future-apu-clock':3,'reentry':4,'recovery':0}[kind]
                assert vals[0]==bytes([status]),(index,kind,'status',vals[0])
                if kind in ('wrap','recovery'):
                    expected=row['after'];assert vals[1][:0x160]+vals[1][0x200:]==expected[:0x160]+expected[0x200:],(index,kind,'RAM')
                    assert vals[2]==row['video_after']
                    dev=bytearray(row['device_after']);dev[-4:]=struct.pack('<I',(int.from_bytes(dev[-4:],'little')+offset)&0xffffffff)
                    assert vals[3]==dev
                    assert vals[4]==struct.pack('<IIBBH',(row['end']+offset)&0xffffffff,0,0,0,0)
                    assert vals[5][:3]==bytes(3)
                    feed=bytearray()
                    for n in range(0,len(row['feed']),8):
                        t,k,addr,value=struct.unpack('<IBHB',row['feed'][n:n+8]);feed.extend(struct.pack('<IBHBH',(t+offset)&0xffffffff,k,addr,value,row['source_io_pcs'][n//8]))
                    assert int.from_bytes(vals[6],'little')==len(feed)//10
                    assert emu.memory('SPIRAM',0x1b000,len(feed))==feed
                else:
                    assert vals[1][:0x160]+vals[1][0x200:]==row['before'][:0x160]+row['before'][0x200:]
                    assert vals[3]==device
                    if kind=='reentry':assert vals[4]==clock and vals[5]==context and vals[6]==bytes(2) and vals[2]==row['video']
                    else:
                        assert vals[4]==struct.pack('<IIBBH',(start+19)&0xffffffff,0,0,0,0)
                        assert vals[5][:3]==bytes(3) and vals[6]==b'\x01\0'
                        expected=bytearray(row['video']);expected[2083]=next((b for b in check_nmi.PRIORITY if row['before'][7]&b),0)
                        assert vals[2]==expected
                digest.update(b''.join(vals));results.append(dict(index=index,kind=kind,status=status))
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for lo,raw in guards:assert emu.memory('SPIRAM',lo,len(raw))==raw
        for lo,raw in internal:assert emu.memory('SRAM',lo,len(raw))==raw
    assert all(h(p)==v for p,v in manifest['inputs'].items())
    report=dict(passed=True,scope=__doc__,tool_sha256=h(__file__),fixture_manifest_sha256=h(d/'fixture.json'),
        emulator_sha256=h(args.emulator),rom_sha256=rom.digest,cases=len(results),abi_checked=sorted(abi),
        results=results,state_digest=digest.hexdigest(),input_timing_feed=False,normal_gameplay_qualified=False)
    write_if_changed(d/'edges/report.json',json.dumps(report,indent=2)+'\n');print('PASS: native-timed NMI rollover, error unwind, reentry and recovery',len(results),'cases',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
