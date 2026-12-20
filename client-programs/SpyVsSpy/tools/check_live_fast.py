#!/usr/bin/env python3
"""Boot and exercise the single-UZE live AI/world integration prototype.

Compare every published cache pixel against original CHR/OAM/nametable data;
check context restoration, immutable assets/flash and measured publication
cadence. This is not a qualification of real-time or power-on source timing.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from live_world_oracle import Oracle
from PIL import Image
from audit_reference import picture
from check_fat import write_memory
from check_raster256 import WIDTHS
from check_stream_sprites import decoded_native
from mainloop_oracle import WorkEmulator
from nes_colors import NES_REFERENCE_RGB
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from title_assets import dac


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    elf=ROOT/'default/SpyLiveFast.elf';uze=elf.with_suffix('.uze')
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    paths=('tools/live_world_oracle.py','tools/check_timed_world.py','tools/timed_world_vectors.py','tools/fix_fast_vectors.py','data/native/live-fast/vectors.json','livefastinfo.properties','src/live_fast_video.S','src/live_fast_main.S','src/live_fast_platform.S','src/live_fast_video_config.h','src/stream_retained_render.S','src/stream_incremental_stage.S','tools/generate_stream_incremental.py','data/native/stream-incremental/sprites.S','default/Makefile.live-fast','tools/check_live_fast.py','data/native/timed-bulk/world.S','tools/generate_timed_bulk.py','tools/dense_bulk_codegen.py','src/source_bulk_oam.S','src/timed_world_io.S',
        'src/source_phase.S','src/source_phase_fast.S','src/source_phase_span.S','src/source_phase_bridge.S','src/source_fast_bridge.S','src/source_fast_work.S','src/timed_fast_io.S','tools/dense_fast_codegen.py','tools/generate_timed_fast.py','src/source_phase_work.S','src/stream_runtime.S','src/stream_background.S',
        'src/ppu_config.h','src/storage_config.h','src/state_access.h','src/source_abi.h','data/storage.inc','data/stream/config.inc','data/stream/foreground-pair-encode.bin','data/stream/foreground-pair-indices.bin','data/stream/pair-indices.bin','data/stream/nes-dac.bin','videoModeSpyFast/videoMode.def.h','src/stream_sprites.S','src/stream_cells.S','src/source_data.S','src/state_cache.S','videoModeSpyFast/scanout.S')
    inputs={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    rom=Rom.read(source_rom());directory=ROOT/'data/tests/live-fast';payload=(ROOT/'data/SpyVsSpy.dat').read_bytes()
    rows=[];pictures=set();states=[]
    with WorkEmulator(args.emulator,uze,directory/'emulator',filename='SpyVsSpy.uze') as emu:
        def address(n):return symbols[n]&65535
        def put(addr,data):
            while data:
                n=min(len(data),4096-(addr&4095));write_memory(emu,'SRAM',addr&4095,data[:n]);addr+=n;data=data[n:]
        def read(addr,n):
            out=b''
            while n:
                k=min(n,4096-(addr&4095));out+=emu.memory('SRAM',addr&4095,k);addr+=k;n-=k
            return out
        def stop(n):
            emu.command(f'RUN_TO {symbols[n]//2}');emu.wait();r=emu.command('READ_REGS')
            assert r['pc']==symbols[n]//2,('unexpected stop',n,r,read(address('spy_live_status'),1))
            return r
        stop('main');emu.command('SD_RESET');emu.command(f"BREAK SET {symbols['spy_live_failed']//2}")
        stack_start=address('__bss_end');put(stack_start,bytes([0xa7])*(0x10e0-stack_start))
        flash=emu.memory('FLASH',0,65536)
        stop('spy_live_initialized');print('Native initialization complete',flush=True)
        oracle=Oracle(MPU,rom)
        oracle.initialize()
        initial=bytearray(emu.memory('SPIRAM',0x10000,2048));initial[:256]=read(0xd1c,256);initial[0x400:0x480]=read(0xe34,128);initial[0x7a0:0x7c0]=read(0xeb4,32)
        assert initial[:0x160]+initial[0x200:]==bytes(oracle.bus[:0x160])+bytes(oracle.bus[0x200:2048]),'source initialization state'
        emu.command('PROFILE CLEAR');emu.command('PROFILE ON')
        prior=None
        for index in range(args.frames):
            # Exercise actual kernel pad input, held long enough for source
            # controller polling despite this prototype's slow simulation.
            raw=0 if index<2 else 0x80 if index<6 else 0
            other=0 if raw==0 else 0x40
            oracle.next(0 if raw==0 else 1,0 if other==0 else 2)
            registers=stop('spy_live_published');ctx=emu.memory('SPIRAM',0x15924,144)
            state=emu.memory('SPIRAM',0x10000,2048);video=emu.memory('SPIRAM',0x15000,2340)
            expected_state=bytes(oracle.bus[:2048])
            assert state[:0x160]+state[0x200:]==expected_state[:0x160]+expected_state[0x200:],('continuous source RAM',index,[(hex(i),a,b) for i,(a,b) in enumerate(zip(state,expected_state)) if a!=b and (i<0x160 or i>=0x200)][:12])
            assert video==oracle.picture(),('continuous source video',index)
            assert ctx[:60]==oracle.bus.device(),('continuous source devices',index,[(i,a,b) for i,(a,b) in enumerate(zip(ctx[:60],oracle.bus.device())) if a!=b],ctx[60:64].hex(),oracle.cpu.processorCycles)
            assert ctx[78:105]==oracle.phase.state,('continuous source phase',index)
            assert int.from_bytes(ctx[60:64],'little')==oracle.cpu.processorCycles&0xffffffff,('continuous source clock',index)
            r=registers['regs'];a,x,y,c,nz=(r[i] for i in (2,3,4,5,6))
            assert (a,x,y,c,nz==0,bool(nz&128))==(oracle.cpu.a,oracle.cpu.x,oracle.cpu.y,oracle.cpu.p&1,bool(oracle.cpu.p&2),bool(oracle.cpu.p&128)),('continuous source registers',index,(a,x,y,c,nz),(oracle.cpu.a,oracle.cpu.x,oracle.cpu.y,oracle.cpu.p&1,oracle.cpu.p&2,oracle.cpu.p&128),oracle.cpu.pc)
            cpu=bytearray(65536);cpu[:2048]=state;cpu[0]=ctx[0];cpu[1]=video[2080];cpu[0x200:0x300]=video[2084:2340]
            ppu=bytearray(16384);ppu[0x2000:0x2800]=video[:2048];ppu[0x3f00:0x3f20]=video[2048:2080]
            expected=bytes(dac(NES_REFERENCE_RGB[c]) for c in picture(chr_pixels(rom.chr),cpu,ppu)[1])
            actual,_,_=decoded_native(emu,symbols)
            assert actual[8*256:232*256]==expected[8*256:232*256],('published pixels',index,[(i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:12])
            source_time=int.from_bytes(ctx[60:64],'little');digest=sha256(actual).hexdigest();pictures.add(digest);states.append(state)
            row=dict(index=index,source_time=source_time,avr_cycles=registers['cycle'],input=[raw,other],picture_sha256=digest,
                player_positions=list(state[0x1e:0x20]+state[0x3e:0x40]),source_clock_byte=state[0x0c])
            if prior:
                row['publication_avr_cycles']=registers['cycle']-prior['avr_cycles']
                row['source_cycles']=(source_time-prior['source_time'])&0xffffffff
                assert row['source_cycles']>0
            prior=row;rows.append(row)
            if index in (0,args.frames-1):
                rgb=bytes(c for v in actual for c in ((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*255//3))
                Image.frombytes('RGB',(256,224),rgb[8*256*3:232*256*3]).save(directory/f'frame-{index:03d}.png')
            if index==args.frames-1:
                previous=None;emu.command('VIDEO_BEAM ENABLE')
                for yline in range(224):
                    emu.command(f'RASTER_BREAK SET {yline+17} 1800');emu.wait()
                    beam=emu.command('VIDEO_BEAM READ 0 1820')
                    expanded=bytes(c for x,c in enumerate(expected[(yline+8)*256:(yline+9)*256]) for _ in range(WIDTHS[x%8]))
                    assert bytes(beam['pixels'][299:1771])==expanded,('live beam',yline)
                    assert beam['pixels'][1771:1800]==[0]*29,('beam cutoff',yline)
                    if previous is not None:assert beam['line_start_abs']-previous==1820,('beam cadence',yline,beam['line_start_abs']-previous)
                    previous=beam['line_start_abs']
                emu.command('RASTER_BREAK CLEAR')
            next_raw=0 if index+1<2 or index+1>=6 else 0x80
            emu.command(f'SET_INPUT 0 {next_raw} 1000000')
            emu.command(f'SET_INPUT 1 {0 if next_raw==0 else 0x40} 1000000')
            stop('spy_live_resume')
            assert read(0x100,144)==ctx,('logic context restore',index)
            assert read(0xd1c,256)==state[:256]
            assert read(0xe34,160)==state[0x400:0x480]+state[0x7a0:0x7c0]
            assert read(address('render_lines_count'),1)==b'\0'
            assert read(address('spy_live_status'),1)==b'\0'
            print('PASS: live publication',index,'source time',source_time,'positions',row['player_positions'],flush=True)
        emu.command('PROFILE OFF')
        batches={name:emu.command(f'READ_PROFILE {symbols[label]//2} 1')['samples'][0]['hits'] for name,label in (('copy','.Bcopy_active'),('clear','.Bclear_active'))}
        assert all(batches.values()),('bulk paths unobserved',batches)
        source_counts=dict(foreground_instructions=oracle.foreground,handler_instructions=oracle.handler,nmi_events=oracle.events)
        oracle.close()
        assert states[5][0x1e]>states[1][0x1e] and states[7][0x1e]==states[6][0x1e],'controller1 movement/release'
        assert states[5][0x3e]<states[1][0x3e] and states[7][0x3e]==states[6][0x3e],'controller2 movement/release'
        assert emu.memory('FLASH',0,65536)==flash
        assert emu.memory('SPIRAM',0,len(payload))==payload
        stack=read(stack_start,0x10e0-stack_start)
        untouched=next((i for i,v in enumerate(stack) if v!=0xa7),len(stack))
        assert untouched>=16,('insufficient stack guard',untouched)
    for p,h in inputs.items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,p
    report=dict(passed=True,scope=__doc__,sources=inputs,rom_sha256=rom.digest,uze_sha256=sha256(uze.read_bytes()).hexdigest(),
        elf_sha256=sha256(elf.read_bytes()).hexdigest(),emulator_sha256=sha256(Path(args.emulator).read_bytes()).hexdigest(),
        guarded_bulk_batches=batches,continuous_source_comparison=source_counts,frames=rows,distinct_pictures=len(pictures),published_pixels_verified=len(rows)*57344,uncropped_beam_pixels_verified=57344,source_viewport=[8,232],stack_guard_untouched=untouched,
        complete_gameplay=False,real_time_qualified=False,power_on_alignment_qualified=False,audio_output=False,rollback=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS: live prototype',len(rows),'publications,',len(pictures),'pictures;',untouched,'guard bytes',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');p.add_argument('--frames',type=int,default=8);main(p.parse_args())
