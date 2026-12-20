#!/usr/bin/env python3
"""Check continuous mixer cadence during bounded repeat-cell SPI reception.

Compare native samples/state with the standalone verified stage; capture sync
and PWM for complete fields. Source APU controls and SPI streaming remain open.
"""
import argparse
from bisect import bisect_right
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import random
import shutil
from build_repeat_rx_video import build
from check_fat import write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def trace(emu,command,count_key='count'):
    status=emu.command(command+' STATUS');assert status['first_seq']==0,('Trace overflow',command,status)
    rows=[];seq=0
    while len(rows)<status[count_key]:
        reply=emu.command(f'{command} READ {seq} 128');assert reply['events']
        rows+=reply['events'];seq=reply['next_seq']
    assert len(rows)==status[count_key]
    return rows


def main(args):
    args.fixture_name='repeat-rx-cadence'
    _,elf,symbols,dependencies=build(args)
    directory=ROOT/'data/tests/repeat-rx-cadence';directory.mkdir(parents=True,exist_ok=True)
    paths=('tools/check_repeat_rx_cadence.py','tools/build_repeat_rx_video.py','tools/generate_repeat_rx_scanline.py','tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py',
           'tools/check_fat.py','tools/emulator.py','src/apu_inline.S','src/apu_inline.h','data/tests/sparse-frame/fields/admission-00.bin')
    hashes={p:h(ROOT/p) for p in paths};deps={str(p):h(p) for p in dependencies};elf_hash=h(elf);cartridge=h(elf.with_suffix('.uze'))
    raw=(ROOT/paths[-1]).read_bytes();a=lambda n:symbols[n]&65535
    source=bytes((i*73+19)&255 for i in range(2048));rng=random.Random(0x43414445);seeds=[]
    for i in range(64):
        seed=bytearray(rng.randrange(256) for _ in range(24));seed[19]&=127;seed[20]=i%2
        seed[21]=(0,1,2,255)[i%4];seed[22]=(0,1,2,255)[i//4%4];seed[16]=(0,1,255)[i%3]
        seeds.append(bytes(seed))
    if args.quick:seeds=seeds[:4]
    phases=[];fields=[]
    (directory/'run').mkdir(exist_ok=True)
    dump=directory/'run/coderom.bin'
    if not dump.exists():dump.symlink_to('/dev/null')
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'run') as emu:
        def stop(name):
            emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==symbols[name]//2,(name,emu.command('READ_REGS'))
        def reference(seed):
            stop('field_video_run');write_memory(emu,'SRAM',a('field_video_kind'),b'\2')
            write_memory(emu,'SRAM',a('spy_packed_audio'),seed);stop('field_video_done')
            return emu.memory('SRAM',a('spy_packed_audio'),24)
        stop('field_video_ready');write_memory(emu,'SRAM',0x100,source)
        for i,seed in enumerate(seeds):
            gold=reference(seed)
            for phase,cycles,edge,pwm_clock in ((1,192,62,8),(2,141,135,7),(4,140,None,7)):
                stop('field_video_run');write_memory(emu,'SRAM',a('field_video_kind'),bytes([3,phase]))
                write_memory(emu,'SRAM',a('spy_packed_audio'),seed);stop('update_sound')
                emu.commands(f'WRITE_REG R{r} {(r*37+i*53+phase)&255}' for r in range(2,30))
                before=emu.command('READ_REGS');emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS');emu.command('MEM_TRACE DISABLE')
                events=trace(emu,'MEM_TRACE');elapsed=after['cycle']-before['cycle']
                assert elapsed==cycles,(phase,elapsed,cycles)
                for r in range(1,30):assert before['regs'][r]==after['regs'][r],('Kernel mixer ABI',r,phase)
                assert emu.memory('SRAM',a('spy_packed_audio'),24)==gold,('Kernel mixer state',i,phase)
                sync=[dict(clock=e['abs_cycle']-before['cycle'],value=e['value']&1) for e in events
                      if e['region']=='IO' and e['mode']=='W' and e['addr']==0x25]
                pwm=[dict(clock=e['abs_cycle']-before['cycle'],value=e['value']) for e in events
                     if e['region']=='IO' and e['mode']=='W' and e['addr']==0xb3]
                assert sync==([] if edge is None else [dict(clock=edge,value=1)]),(phase,sync)
                assert pwm==[dict(clock=pwm_clock,value=seed[23])]
                assert not any(e['region']=='IO' and e['addr'] in (0x4c,0x4d,0x4e) for e in events)
                phases.append(dict(case=i,phase=phase,cycles=cycles,sync=sync,pwm=pwm))
                stop('field_video_done')
        print(f'PASS: {len(phases)} kernel mixer phase/state/ABI cases',flush=True)
        # Generate continuous reference output before enabling interrupts.
        continuous=[]
        for seed in seeds[:1 if args.quick else 4]:
            state=seed;values=[]
            for n in range(524):
                values.append(state[23]);state=reference(state)
            continuous.append((seed,values,state))
        external=bytearray((n*73+(n>>3)*17+0x51)&255 for n in range(0x20000))
        external[0x15924:0x15924+len(raw)]=raw
        write_memory(emu,'SPIRAM',0,external)
        write_memory(emu,'SRAM',a('field_video_rx_count'),bytes([0,1,0xf8,0xff]))
        cursor=0

        legacy=(0xffff).to_bytes(4,'little')+bytes((i*73+17)&255 for i in range(96))
        repeat=b'\xff'*4+bytes(4)+bytes.fromhex('feffffff')+bytes(2)
        write_memory(emu,'SRAM',a('spy_pair_row0'),legacy+bytes(128-len(legacy)))
        write_memory(emu,'SRAM',a('spy_pair_row1'),repeat+bytes(128-len(repeat)))
        write_memory(emu,'SRAM',a('spy_pair_palpacked'),bytes(4))
        write_memory(emu,'SRAM',a('field_video_kind'),b'\0\0\0');stop('field_video_armed')
        lut=emu.memory('SRAM',0x900,1025)
        stop('spy_video_repeat_rx')
        for i,(seed,values,gold) in enumerate(continuous):
            displayed=not args.blank and i<2
            target='spy_video_repeat_rx' if displayed else 'VideoModeVsync'
            if not displayed:
                write_memory(emu,'SRAM',a('render_lines_count'),b'\0')
                if i==2 or args.blank and i==0:stop(target)
            receive_count=(127,128,1,128)[i]
            pointer=a('spy_repeat_rx_buffer')
            write_memory(emu,'SRAM',pointer,bytes([0xa7])*128)
            write_memory(emu,'SRAM',a('spy_repeat_rx_pointer'),pointer.to_bytes(2,'little')+bytes([receive_count]))
            write_memory(emu,'SRAM',a('spy_packed_audio'),seed)
            emu.commands(['AUDIO_DEBUG CLEAR','AUDIO_DEBUG ENABLE','LOGIC_TRACE MASK 4','LOGIC_TRACE CLEAR','LOGIC_TRACE ENABLE'])
            starts=[]
            for n in range(2):
                starts.append(emu.command('READ_REGS')['cycle'])
                emu.command('STEP_INTO');emu.wait();stop(target)
            end=emu.command('READ_REGS')['cycle'];emu.commands(['AUDIO_DEBUG DISABLE','LOGIC_TRACE DISABLE'])
            samples=trace(emu,'AUDIO_DEBUG');sync=trace(emu,'LOGIC_TRACE')
            write_if_changed(directory/f'capture-{i}.json',json.dumps(dict(starts=starts,end=end,samples=samples,sync=sync),indent=2)+'\n')
            assert len(samples)==524,('Full-field sample count',len(samples))
            deltas=[b['cycle']-a['cycle'] for a,b in zip(samples,samples[1:])]
            assert set(deltas)=={1820},('Sample cadence',sorted(set(deltas)))
            assert [s['value'] for s in samples]==values,('Continuous sample values',i)
            assert emu.memory('SRAM',a('spy_packed_audio'),24)==gold,('Continuous mixer state',i)
            assert starts[1]-starts[0]==end-starts[1]==476840
            lows=[];last=None
            for event in sync:
                if event['value']==0:last=event['abs_cycle']
                elif last is not None:lows.append(event['abs_cycle']-last);last=None
            assert set(lows)=={68,142,774},('SYNC widths',sorted(set(lows)))
            assert Counter(lows)=={68:24,142:506,774:12},('SYNC counts',Counter(lows))
            falling=[event['abs_cycle'] for event in sync if event['value']==0]
            for sample in samples:
                index=bisect_right(falling,sample['cycle'])-1
                assert index>=0 and sample['cycle']-falling[index]==14,('PWM/SYNC phase',sample)
            assert emu.memory('SRAM',0x100,2048)==source and emu.memory('SRAM',0x900,1025)==lut
            received=receive_count if displayed else 0
            expected=bytes(external[(0x1fff8+cursor+n)&0x1ffff] for n in range(received))
            assert emu.memory('SRAM',pointer,128)==expected+bytes([0xa7])*(128-received)
            assert emu.memory('SRAM',a('spy_repeat_rx_pointer'),3)==(pointer+received).to_bytes(2,'little')+bytes([receive_count-received])
            cursor+=received
            assert emu.memory('SPIRAM',0,len(external))==external
            fields.append(dict(case=i,received_bytes=received,receive_capacity=receive_count,rendering_enabled=displayed,fields=2,samples=524,sample_interval=1820,field_clocks=476840,
                low_widths=sorted(set(lows)),sample_sha256=sha256(bytes(values)).hexdigest(),final_state=gold.hex(),capture_sha256=h(directory/f'capture-{i}.json')))
            print(f'PASS: complete-field mixer cadence case {i}',flush=True)
    assert hashes=={p:h(ROOT/p) for p in paths} and deps=={p:h(p) for p in deps}
    assert h(elf)==elf_hash and h(elf.with_suffix('.uze'))==cartridge
    report=dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=elf_hash,fixture_uze_sha256=cartridge,
        kernel_phase_cases=len(phases),phases=phases,fields=fields,complete_fields=sum(v['fields'] for v in fields),
        samples_checked=sum(v['samples'] for v in fields),kernel_registers_preserved=True,source_lut_and_external_field_preserved=True,
        full_frame_mixer_cadence_qualified=True,source_apu_clock_integrated=False,source_sound_frontend_integrated=False,
        physical_nes_geometry_qualified=False,explicit_and_repeat_packets_alternate=True,active_spi_shadow_reception_implemented=True,received_rows_feed_raster=False,active_spi_streaming_implemented=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--quick',action='store_true')
    p.add_argument('--blank',action='store_true');main(p.parse_args())
