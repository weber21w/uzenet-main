#!/usr/bin/env python3
"""Qualify the sparse SRAM pixel kernel with uncropped native DAC beam data.

The fixture repeats one native-produced or synthetic packed row. This isolates
the pixel paths; it does not stream a 240-row field or integrate gameplay.
1472-clock active span and pixel pitch remain provisional hardware geometry.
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
from emulator import Emulator
from generate_sparse_scanline import generate,WIDTHS
from rom import ROOT,write_if_changed
from sparse_format import unpack,pair_tables
from nes_colors import NES_REFERENCE_RGB
from title_assets import dac


def build(args):
    directory=ROOT/'data/tests/sparse-pixels';obj=directory/'obj';obj.mkdir(parents=True,exist_ok=True)
    write_if_changed(ROOT/'data/sparse/scanline.inc',generate())
    kernel=Path(args.kernel).resolve();link=(kernel/'uzebox_linkscript.x').read_text()
    link,n=re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0','data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000',link);assert n==1
    link=link.replace('  .bss   : AT (ADDR (.bss))','  .bss 0x800d01 : AT (ADDR (.bss))')
    script=ROOT/'data/sparse-raster.ld';write_if_changed(script,link)
    sources={'video':kernel/'uzeboxVideoEngineCore.s','mixer':kernel/'soundMixerNull.s','platform':ROOT/'src/platform.S',
        'palette':ROOT/'src/sparse_palette.S','spiram':kernel/'spiram.s','fixture':ROOT/'tests/sparse_video_fixture.S'}
    flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-I..','-I'+str(kernel),
        '-include','../src/sparse_video_config.h','-MMD','-MP','-x','assembler-with-cpp']
    objects=[];dependencies=set()
    for name,path in sources.items():
        target=obj/(name+'.o');subprocess.run([args.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
        first=target.with_suffix('.d').read_text().replace('\\\n',' ').splitlines()[0].split(':',1)[1]
        dependencies.update((ROOT/'default'/p).resolve() for p in shlex.split(first))
    dependencies.add(kernel/'uzebox_linkscript.x')
    elf=directory/'sparse-pixels.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100',
        '-T'+str(script),*objects,'-o',str(elf)],check=True)
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return directory,elf,symbols,dependencies


def cases():
    palette=bytes((i*17+7)&63 for i in range(32));pal=bytes([0xe4])*4
    for upper in (False,True):
        for start in range(0,256,64):
            foreground=bytes((start+i)&255 for i in range(64));background=bytes((i*53+start)&255 for i in range(32))
            data=(0xffff0000 if upper else 0xffff).to_bytes(4,'little')+(background+foreground if upper else foreground+background)
            yield f'all-pairs-{int(upper)}-{start}',data,pal,palette,30,None
    for start in range(0,256,64):
        line=bytes(4)+bytes((start+i)&255 for i in range(64))
        yield f'background-pairs-{start}',line,pal,palette,30,None
    directory=ROOT/'data/tests/sparse-frame/fields'
    for name in ('maximum-line-capacity','captured-title','synthetic-a0-1e'):
        raw=(directory/(name+'.bin')).read_bytes();offsets=struct.unpack_from('<241H',raw,64)
        y=max(range(240),key=lambda y:offsets[y+1]-offsets[y])
        line=raw[606+offsets[y]:606+offsets[y+1]];pal=raw[546+y//16*4:550+y//16*4]
        yield name,line,pal,raw[16:48],raw[6],str((directory/(name+'.bin')).relative_to(ROOT))


def expected(line,pal,palette,mask):
    ids=unpack(line);pages=bytes((pal[i//4]>>(i%4*2))&3 for i in range(16));out=bytearray()
    for x,identity in enumerate(ids):
        index=(pages[x//16]*4+identity if identity else 0) if identity<4 else 17+((identity-4)//3)*4+(identity-4)%3
        code=palette[index]&(48 if mask&1 else 63);out.append(dac(NES_REFERENCE_RGB[code]))
    return bytes(out)


def main(args):
    directory,elf,symbols,dependencies=build(args)
    if args.build_only:
        print('Built sparse pixel-kernel qualification:',elf.with_suffix('.uze'));return
    assert args.emulator, 'An emulator is required for the beam checks'
    rows=list(cases())
    if args.limit:rows=rows[:args.limit]
    paths=('videoModeSpySparse/scanout.S','videoModeSpySparse/videoMode.def.h','src/sparse_video_config.h','src/sparse_palette.S','src/sparse_config.h',
        'default/Makefile.sparse-pixels',
        'src/platform.S','tests/sparse_video_fixture.S','tools/check_sparse_pixel_kernel.py','tools/generate_sparse_scanline.py','tools/sparse_format.py',
        'data/sparse/scanline.inc','data/sparse-raster.ld','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin','data/stream/nes-dac.bin',
        *(r[-1] for r in rows if r[-1]))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths};reports=[];body_cycles=set()
    dependency_hashes={str(p):sha256(p.read_bytes()).hexdigest() for p in dependencies}
    assert symbols['spy_sparse_video_source']==0x800100 and symbols['spy_sparse_video_lut']==0x800900
    assert symbols['__bss_end']<0x801000
    for name,line,pal,palette,mask,path in rows:
        with Emulator(args.emulator,elf.with_suffix('.uze'),directory/name) as emu:
            a=lambda n:symbols[n]&4095
            emu.command(f'RUN_TO {symbols["sparse_video_ready"]//2}');emu.wait()
            source=bytes((i*73+19)&255 for i in range(2048));write_memory(emu,'SRAM',0x100,source)
            write_memory(emu,'SRAM',a('spy_sparse_video_line'),line+bytes(101-len(line)))
            write_memory(emu,'SRAM',a('spy_sparse_video_palpacked'),pal)
            write_memory(emu,'SRAM',a('sparse_video_mask'),bytes([mask]));write_memory(emu,'SPIRAM',0x15800,palette)
            emu.command(f'RUN_TO {symbols["sparse_video_armed"]//2}');emu.wait();assert emu.memory('SRAM',a('sparse_video_status'),1)==b'\0'
            emu.command('VIDEO_BEAM ENABLE')
            emu.command(f'RUN_TO {symbols["spy_sparse_draw_line"]//2}');emu.wait();before=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            assert before['regs'][28:30]==after['regs'][28:30] and before['regs'][10]==after['regs'][10]
            body_cycles.add(after['cycle']-before['cycle'])
            row=expected(line,pal,palette,mask);expanded=bytes(v for x,v in enumerate(row) for _ in range(WIDTHS[x%8]))
            previous=None;observations=[]
            for y in range(10 if args.inspect else 240):
                emu.command(f'RASTER_BREAK SET {y+9} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820')
                if args.inspect:
                    scores=[(sum(a!=b for a,b in zip(beam['pixels'][at:at+1472],expanded)),at) for at in range(200,340)]
                    best=min(scores);print(name,y,'best',best,'line',None if previous is None else beam['line_start_abs']-previous,flush=True)
                    observations.append(dict(y=y,alignment=best))
                else:
                    assert bytes(beam['pixels'][299:1771])==expanded,(name,y,'Pixels',[(i,a,b) for i,(a,b) in enumerate(zip(beam['pixels'][299:1771],expanded)) if a!=b][:12])
                    assert beam['pixels'][1771:1800]==[0]*29,(name,y,'Black cutoff')
                    if previous is not None:assert beam['line_start_abs']-previous==1820,(name,y,'Cadence',beam['line_start_abs']-previous)
                previous=beam['line_start_abs']
            repeated=0
            if not args.inspect:
                emu.command('RASTER_BREAK CLEAR');emu.frames(2);previous=None
                for y in range(240):
                    emu.command(f'RASTER_BREAK SET {y+9} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820')
                    assert bytes(beam['pixels'][299:1771])==expanded,(name,y,'Repeated field pixels')
                    assert beam['pixels'][1771:1800]==[0]*29
                    if previous is not None:assert beam['line_start_abs']-previous==1820
                    previous=beam['line_start_abs'];repeated+=256
            assert emu.memory('SRAM',0x100,2048)==source,'Full source RAM changed'
            reports.append(dict(name=name,rows=len(observations) if args.inspect else 240,source=path,observations=observations,
                repeated_field_pixels=repeated,input_row_sha256=sha256(line).hexdigest()))
            print('PASS: sparse pixel row',name,flush=True)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    assert dependency_hashes=={p:sha256(Path(p).read_bytes()).hexdigest() for p in dependency_hashes}
    if not args.inspect:
        report=dict(passed=True,scope=__doc__,sources=hashes,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),
            dependencies=dependency_hashes,selected_draw_function_cycles=sorted(body_cycles),
            pixel_intervals=WIDTHS,active_cycles=1472,line_cycles=1820,full_source_ram_bytes=2048,lut_bytes=1025,
            bss_end=symbols['__bss_end']&65535,spi_prefetch_implemented=False,full_field_streaming_implemented=False,
            physical_nes_geometry_qualified=False,gameplay_integrated=False,results=reports)
        write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator');p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--inspect',action='store_true');p.add_argument('--limit',type=int)
    p.add_argument('--build-only',action='store_true');main(p.parse_args())
