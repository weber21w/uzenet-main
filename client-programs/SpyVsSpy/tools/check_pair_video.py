#!/usr/bin/env python3
"""Qualify native SPI expansion followed by alternating pair-index scanout.

Two rows are expanded before arming scanout and then repeated over 240 lines.
No active SPI streaming, source cadence, final physical geometry or gameplay
integration is claimed. All source palettes and logical pixels are retained.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import shlex
import struct
import subprocess
from check_fat import write_memory
from check_pair_receiver import pairs
from check_sparse_pixel_kernel import cases,expected
from emulator import Emulator
from generate_pair_scanline import generate,WIDTHS
from rom import ROOT,write_if_changed


def build(args):
    directory=ROOT/'data/tests/pair-video';obj=directory/'obj';obj.mkdir(parents=True,exist_ok=True)
    write_if_changed(ROOT/'data/sparse/pair-scanline.inc',generate());kernel=Path(args.kernel).resolve()
    link=(kernel/'uzebox_linkscript.x').read_text()
    link,n=re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0','data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000',link);assert n==1
    link=link.replace('  .bss   : AT (ADDR (.bss))','  .bss 0x800d01 : AT (ADDR (.bss))')
    script=directory/'link.ld';write_if_changed(script,link)
    sources={'video':kernel/'uzeboxVideoEngineCore.s','mixer':kernel/'soundMixerNull.s','platform':ROOT/'src/platform.S',
        'palette':ROOT/'src/sparse_palette.S','spiram':kernel/'spiram.s','begin':ROOT/'src/sparse_prefetch.S',
        'expand':ROOT/'src/sparse_pairs.S','fixture':ROOT/'tests/pair_video_fixture.S'}
    flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-I..','-I'+str(kernel),
        '-include','../src/pair_video_config.h','-MMD','-MP','-x','assembler-with-cpp']
    objects=[];dependencies={kernel/'uzebox_linkscript.x',script}
    for name,path in sources.items():
        target=obj/(name+'.o');subprocess.run([args.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
        first=target.with_suffix('.d').read_text().replace('\\\n',' ').splitlines()[0].split(':',1)[1]
        dependencies.update((ROOT/'default'/p).resolve() for p in shlex.split(first))
    elf=directory/'pair-video.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100',
        '-T'+str(script),*objects,'-o',str(elf)],check=True)
    sections=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True)
    sizes={p[0]:int(p[1]) for line in sections.splitlines() if len(p:=line.split())==3 and p[0].startswith('.')}
    assert sizes.get('.data',0)==0,'Fixture linker requires empty initialized data'
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return directory,elf,symbols,dependencies


def fixtures():
    for name,line,pal,palette,mask,path in cases():
        if path:
            raw=(ROOT/path).read_bytes();offsets=struct.unpack_from('<241H',raw,64)
            y=max(range(240),key=lambda y:offsets[y+1]-offsets[y])^1
            line1=raw[606+offsets[y]:606+offsets[y+1]]
            assert raw[546+y//16*4:550+y//16*4]==pal
        else:line1=line[:4]+line[5:]+line[4:5]
        yield name,line,line1,pal,palette,mask,path
    first=next(cases());name,line,pal,palette,mask,path=first
    yield 'grayscale',line,line[:4]+line[5:]+line[4:5],pal,palette,mask|1,path


def main(args):
    directory,elf,symbols,dependencies=build(args)
    if args.build_only:print(f'Built two-row pair qualification cartridge: {elf.with_suffix(".uze")}');return
    assert args.emulator,'--emulator is required for verification'
    rows=list(fixtures())
    if args.limit:rows=rows[:args.limit]
    paths=('src/sparse_pairs.S','src/sparse_prefetch.S','src/pair_video_config.h','videoModeSpyPairs/scanout.S',
        'videoModeSpyPairs/videoMode.def.h','tests/pair_video_fixture.S','tools/check_pair_video.py','tools/check_pair_receiver.py',
        'tools/check_sparse_pixel_kernel.py','tools/generate_pair_scanline.py','tools/generate_sparse_scanline.py','tools/sparse_format.py','tools/emulator.py',
        'data/sparse/pair-scanline.inc',*(r[-1] for r in rows if r[-1]))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths};dep_hashes={str(p):sha256(p.read_bytes()).hexdigest() for p in dependencies}
    assert symbols['spy_pair_source']==0x800100 and symbols['spy_pair_lut']==0x800900
    assert symbols['spy_pair_row1']-symbols['spy_pair_row0']==128
    assert symbols['spy_pair_palrow']-symbols['spy_pair_workspace']==256
    assert symbols['spy_pair_palpacked']-symbols['spy_pair_workspace']==272
    results=[];beam_pixels=0;cycles=set()
    for name,line0,line1,pal,palette,mask,path in rows:
        with Emulator(args.emulator,elf.with_suffix('.uze'),directory/name) as emu:
            a=lambda n:symbols[n]&65535
            def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
            stop('pair_video_ready');source=bytes((i*73+19)&255 for i in range(2048));write_memory(emu,'SRAM',0x100,source)
            seed=bytes((i*53+7)&255 for i in range(278));write_memory(emu,'SRAM',a('spy_pair_workspace'),seed)
            write_memory(emu,'SRAM',a('spy_pair_palpacked'),pal)
            write_memory(emu,'SRAM',a('pair_video_mask'),bytes([mask]));write_memory(emu,'SRAM',a('pair_video_bank'),bytes([1,0,0x80]))
            write_memory(emu,'SPIRAM',0x15800,palette);stream=line0+line1+bytes(range(16));write_memory(emu,'SPIRAM',0x18000,stream)
            stop('pair_video_expanded')
            assert emu.memory('SRAM',a('pair_video_status'),1)==b'\0'
            assert emu.memory('SRAM',a('pair_video_lengths'),2)==bytes([len(line0),len(line1)])
            decoded=pairs(line0)+pairs(line1);assert emu.memory('SRAM',a('spy_pair_workspace'),256)==decoded
            assert emu.memory('SRAM',a('spy_pair_palrow'),16)==seed[256:272]
            stop('pair_video_armed');pages=bytes(9+((pal[i//4]>>(i%4*2))&3) for i in range(16))
            assert emu.memory('SRAM',a('spy_pair_palrow'),16)==pages
            assert emu.memory('SRAM',a('spy_pair_palpacked'),4)==pal
            assert emu.memory('SRAM',a('spy_pair_workspace')+276,2)==seed[276:]
            emu.command('VIDEO_BEAM ENABLE');stop('spy_pair_draw_line');before=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(20),*range(22,26),30,31):assert before['regs'][r]==after['regs'][r],('Draw ABI',r)
            assert before['regs'][28:30]==after['regs'][28:30] and before['sreg']==after['sreg']
            cycles.add(after['cycle']-before['cycle'])
            logical=[expected(line,pal,palette,mask) for line in (line0,line1)]
            beam=[bytes(v for x,v in enumerate(row) for _ in range(WIDTHS[x%8])) for row in logical]
            for repetition in range(2):
                if repetition:emu.command('RASTER_BREAK CLEAR');emu.frames(2)
                previous=None
                for y in range(240):
                    emu.command(f'RASTER_BREAK SET {y+9} 1800');emu.wait();data=emu.command('VIDEO_BEAM READ 0 1820')
                    assert bytes(data['pixels'][299:1771])==beam[y&1],(name,y,'Alternating row pixels')
                    assert data['pixels'][1771:1800]==[0]*29
                    if previous is not None:assert data['line_start_abs']-previous==1820
                    previous=data['line_start_abs'];beam_pixels+=256
            assert emu.memory('SRAM',a('spy_pair_workspace'),256)==decoded
            assert emu.memory('SRAM',0x100,2048)==source
            assert emu.memory('SPIRAM',0x18000,len(stream))==stream
            results.append(dict(name=name,source=path,raw_lengths=[len(line0),len(line1)],decoded_pairs_sha256=sha256(decoded).hexdigest(),rows=240,repeated_rows=240))
            print(f'PASS: native SPI-to-pair pixels {name}',flush=True)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    assert dep_hashes=={p:sha256(Path(p).read_bytes()).hexdigest() for p in dep_hashes}
    report=dict(passed=True,scope=__doc__,sources=hashes,dependencies=dep_hashes,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),fixture_uze_sha256=sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),
        beam_pixels=beam_pixels,draw_function_cycles=sorted(cycles),pixel_intervals=WIDTHS,line_cycles=1820,active_cycles=1472,
        shared_workspace_bytes=278,pair_row_bytes=128,pair_row_buffers=2,bss_end=symbols['__bss_end']&65535,
        source_ram_preserved=True,expanded_rows_preserved=True,spi_stream_unchanged=True,
        active_spi_overlap_implemented=False,complete_field_streaming_implemented=False,physical_nes_geometry_qualified=False,
        audio_uart_integrated=False,gameplay_integrated=False,results=results)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator');p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--build-only',action='store_true');p.add_argument('--limit',type=int);main(p.parse_args())
