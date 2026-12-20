#!/usr/bin/env python3
"""Measure raw raster entry costs, idle clocks and HSYNC edges in native AVR.

Packets are installed while stopped at HSYNC entry. The visible-line inline
mixer is compared with the independently called reused output-stage API.
Complete field cadence is checked separately by check_packed_cadence.py.
SPI reception and the game sound frontend remain open.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import shutil
import subprocess
from build_packed_field_video import build
from check_fat import write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    directory,elf,symbols,dependencies=build(args)
    directory=ROOT/'data/tests/packed-profile';directory.mkdir(parents=True,exist_ok=True)
    # Keep the exact tested ELF as well as its executable cartridge; another
    # suite rebuilds the shared fixture and assembler debug paths can differ.
    tested=directory/'packed-profile.elf';shutil.copyfile(elf,tested)
    shutil.copyfile(elf.with_suffix('.uze'),tested.with_suffix('.uze'));elf=tested
    binary=directory/'program.bin'
    subprocess.run([args.avr_prefix+'objcopy','-O','binary','-j','.text',str(elf),str(binary)],check=True)
    program=binary.read_bytes();words=len(program)//2
    paths=('tools/profile_packed_raster.py','tools/build_packed_field_video.py','tools/generate_packed_scanline.py',
           'tools/check_fat.py','tools/emulator.py','data/tests/sparse-frame/fields/admission-00.bin')
    hashes={p:h(ROOT/p) for p in paths};deps={str(p):h(p) for p in dependencies};cartridge=h(elf.with_suffix('.uze'));elf_hash=h(elf)
    raw=(ROOT/paths[-1]).read_bytes()
    masks=[0,3,0xc0000000,0x55555555,0xaaaaaaaa,0xffff,0xffff0000,0xff00ff00,0x00ffff00]+[1<<n for n in range(32)]
    rng=random.Random(0x534d4233);seeds=[]
    for i in range(len(masks)):
        seed=bytearray(rng.randrange(256) for _ in range(24));seed[19]&=127;seed[20]=i%2
        seed[21]=(0,1,2,255,1)[i%5];seed[16]=(0,1,255)[i%3];seeds.append(bytes(seed))
    results=[];source=bytes((i*73+19)&255 for i in range(2048));audio=symbols['spy_packed_audio']&65535
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'run') as emu:
        def stop(name):
            emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==symbols[name]//2
        stop('field_video_ready');write_memory(emu,'SRAM',0x100,source)
        references=[]
        for seed in seeds:
            stop('field_video_run');write_memory(emu,'SRAM',symbols['field_video_kind']&65535,b'\2')
            write_memory(emu,'SRAM',audio,seed);stop('spy_inline_output')
            before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            assert after['cycle']-before['cycle']==136
            state=emu.memory('SRAM',audio,24);assert emu.memory('IO',0xb3,1)==seed[23:24]
            references.append(state);stop('field_video_done')
        write_memory(emu,'SPIRAM',0x15924,raw)
        write_memory(emu,'SRAM',symbols['field_video_kind']&65535,b'\0\0\0')
        stop('field_video_armed')
        lut=emu.memory('SRAM',0x900,1025)
        for mask,seed,reference in zip(masks,seeds,references):
            stop('spy_packed_hsync');before=emu.command('READ_REGS')
            pointer=before['regs'][24]+256*before['regs'][25]
            body=bytes((i*73+17)&255 for i in range(64+2*mask.bit_count()))
            packet=mask.to_bytes(4,'little')+body
            write_memory(emu,'SRAM',pointer,packet+bytes(128-len(packet)))
            write_memory(emu,'SRAM',audio,seed)
            emu.command(f'WRITE_REG R22 {len(packet)}')
            emu.commands([f'WRITE_REG R30 {(mask*37+19)&255}',f'WRITE_REG R31 {(mask*53+11)&255}'])
            measured={}
            for name in ('spy_packed_hsync','spy_packed_prefix','spy_packed_draw_line'):
                if name!='spy_packed_hsync':stop(name)
                if name=='spy_packed_draw_line':
                    emu.commands(f'WRITE_REG R{r} {(r*37+mask*17)&255}' for r in range(16,24))
                before=emu.command('READ_REGS')
                emu.commands(['PROFILE CLEAR','PROFILE ON','MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                emu.commands(['PROFILE OFF','MEM_TRACE DISABLE'])
                samples=[]
                replies=emu.commands(f'READ_PROFILE {pc} {min(64,words-pc)}' for pc in range(0,words,64))
                for pc,reply in zip(range(0,words,64),replies):
                    assert len(reply['samples'])==min(64,words-pc)
                    samples.extend(s for s in reply['samples'] if s['hits'])
                elapsed=after['cycle']-before['cycle'];total=sum(s['cycles'] for s in samples)
                assert elapsed==total,(name,elapsed,total)
                idle=sum(s['cycles'] for s in samples if int.from_bytes(program[2*s['pc']:2*s['pc']+2],'little') in (0,0xc000))
                row=dict(cycles=elapsed,idle_cycles=idle,other_cycles=total-idle)
                for r in (1,2,3):assert before['regs'][r]==after['regs'][r],(name,r)
                if name=='spy_packed_hsync':
                    count=emu.command('MEM_TRACE STATUS')['count'];events=[];seq=0
                    while len(events)<count:
                        reply=emu.command(f'MEM_TRACE READ {seq} 128');assert reply['events']
                        events.extend(reply['events']);seq=reply['next_seq']
                    row['sync_edges']=[dict(clock=e['abs_cycle']-before['cycle'],high=e['value']&1)
                        for e in events if e['region']=='IO' and e['mode']=='W' and e['addr']==0x25]
                    assert row['sync_edges']==[dict(clock=2,high=0),dict(clock=144,high=1)]
                    row['pwm_writes']=[dict(clock=e['abs_cycle']-before['cycle'],value=e['value'])
                        for e in events if e['region']=='IO' and e['mode']=='W' and e['addr']==0xb3]
                    assert row['pwm_writes']==[dict(clock=16,value=seed[23])]
                    assert not any(e['region']=='IO' and e['addr']==0x4e for e in events)
                    assert emu.memory('SRAM',audio,24)==reference,('Inline mixer state',mask)
                    for r in (28,29):assert before['regs'][r]==after['regs'][r],(name,r)
                    assert elapsed==159
                elif name=='spy_packed_prefix':
                    assert elapsed==51 and bytes(after['regs'][4:8])==mask.to_bytes(4,'little')
                else:
                    assert elapsed==1506
                    for r in (*range(4,8),30,31):assert before['regs'][r]==after['regs'][r],(name,r)
                for r in (30,31):assert before['regs'][r]==after['regs'][r],(name,'Receive pointer',r)
                if name=='spy_packed_draw_line':
                    for r in range(16,24):assert before['regs'][r]==after['regs'][r],(name,'Receive registers',r)
                measured[name]=row
            assert emu.memory('SRAM',pointer,128)==packet+bytes(128-len(packet))
            assert emu.memory('SRAM',0x100,2048)==source and emu.memory('SRAM',0x900,1025)==lut
            results.append(dict(mask=f'{mask:08x}',raw_bytes=len(packet),entries=measured,
                mixer_seed=seed.hex(),mixer_result=reference.hex()))
    assert hashes=={p:h(ROOT/p) for p in paths} and deps=={p:h(p) for p in deps}
    assert h(elf)==elf_hash and h(elf.with_suffix('.uze'))==cartridge
    report=dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=elf_hash,
        fixture_uze_sha256=cartridge,cases=len(results),results=results,active_spi_overlap_implemented=False,
        source_and_lut_preserved=True,visible_line_mixer_compared=True,mixer_state_bytes=24,
        receive_registers_preserved=True,receive_pointer_preserved=True,
        full_frame_sample_cadence_checked_by_this_suite=False,source_sound_frontend_integrated=False,production_deadline_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(results)} raw raster/mixer profiles, 159/51/1506 clocks, preserved receive registers/pointer')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
