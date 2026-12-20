#!/usr/bin/env python3
"""Verify real sync-slot SPI receives alongside the unchanged sparse pixel kernel.

Seventeen bytes per active line are checked against actual external RAM, including
repeat fields. They are received to a shadow buffer, not yet consumed by pixel
output. This is not sufficient bandwidth for full sparse-field streaming.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import shlex
import subprocess
from check_fat import write_memory
from check_sparse_pixel_kernel import cases,expected
from emulator import Emulator
from generate_sparse_scanline import generate,WIDTHS
from rom import ROOT,write_if_changed


def build(args):
    directory=ROOT/f'data/tests/sparse-prefetch-{args.spacing}';obj=directory/'obj';obj.mkdir(parents=True,exist_ok=True)
    write_if_changed(ROOT/'data/sparse/scanline.inc',generate());kernel=Path(args.kernel).resolve()
    link=(kernel/'uzebox_linkscript.x').read_text();link,n=re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0','data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000',link);assert n==1
    link=link.replace('  .bss   : AT (ADDR (.bss))','  .bss 0x800d01 : AT (ADDR (.bss))')
    script=directory/'link.ld';write_if_changed(script,link)
    sources={'video':kernel/'uzeboxVideoEngineCore.s','mixer':kernel/'soundMixerNull.s','platform':ROOT/'src/platform.S',
        'palette':ROOT/'src/sparse_palette.S','spiram':kernel/'spiram.s','receive':ROOT/'src/sparse_prefetch.S','fixture':ROOT/'tests/sparse_video_fixture.S'}
    flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-I..','-I'+str(kernel),
        '-DSPY_PREFETCH_SPACING='+str(args.spacing),'-include','../src/prefetch_video_config.h','-MMD','-MP','-x','assembler-with-cpp']
    objects=[];dependencies={kernel/'uzebox_linkscript.x'}
    for name,path in sources.items():
        target=obj/(name+'.o');subprocess.run([args.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
        first=target.with_suffix('.d').read_text().replace('\\\n',' ').splitlines()[0].split(':',1)[1]
        dependencies.update((ROOT/'default'/p).resolve() for p in shlex.split(first))
    elf=directory/'sparse-prefetch.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100',
        '-T'+str(script),*objects,'-o',str(elf)],check=True)
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return directory,elf,symbols,dependencies


def trace_hsync(emu,symbols,entry):
    emu.command(f'RUN_TO {symbols[entry]//2}');emu.wait();before=emu.command('READ_REGS')
    emu.command('MEM_TRACE CLEAR');emu.command('MEM_TRACE ENABLE')
    emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
    emu.command('MEM_TRACE DISABLE');events=emu.command('MEM_TRACE READ 0 384')['events']
    for r in range(1,30):assert before['regs'][r]==after['regs'][r],(entry,'ABI',r)
    sync=[dict(clock=e['abs_cycle']-before['cycle'],high=e['value']&1) for e in events if e['region']=='IO' and e['mode']=='W' and e['addr']==0x25]
    reads=[e for e in events if e['region']=='IO' and e['mode']=='R' and e['addr']==0x4e]
    return dict(cycles=after['cycle']-before['cycle'],sync_edges=sync,spi_read_cycles=[e['abs_cycle']-before['cycle'] for e in reads])


def initialize(emu,symbols,row,stream=None):
    name,line,pal,palette,mask,path=row;a=lambda n:symbols[n]&4095
    emu.command(f'RUN_TO {symbols["sparse_video_ready"]//2}');emu.wait()
    source=bytes((i*73+19)&255 for i in range(2048));write_memory(emu,'SRAM',0x100,source)
    write_memory(emu,'SRAM',a('spy_sparse_video_line'),line+bytes(101-len(line)))
    write_memory(emu,'SRAM',a('spy_sparse_video_palpacked'),pal);write_memory(emu,'SRAM',a('sparse_video_mask'),bytes([mask]))
    write_memory(emu,'SPIRAM',0x15800,palette)
    if stream is not None:
        write_memory(emu,'SPIRAM',0x18000,stream)
        write_memory(emu,'SRAM',a('spy_sparse_rx_bank'),bytes([1,0,0x80]))
    emu.command(f'RUN_TO {symbols["sparse_video_armed"]//2}');emu.wait();assert emu.memory('SRAM',a('sparse_video_status'),1)==b'\0'
    return source


def main(args):
    directory,elf,symbols,dependencies=build(args)
    if args.build_only:
        print(f'Built isolated SPI/pixel qualification cartridge: {elf.with_suffix(".uze")}')
        return
    assert args.emulator,'--emulator is required for verification'
    rows=list(cases())
    if args.limit:rows=rows[:args.limit]
    paths=('src/sparse_prefetch.S','src/prefetch_video_config.h','videoModeSpyPrefetch/scanout.S','videoModeSpyPrefetch/videoMode.def.h',
        'tools/check_sparse_prefetch.py','tools/check_sparse_pixel_kernel.py','tools/generate_sparse_scanline.py','data/sparse/scanline.inc',
        *(r[-1] for r in rows if r[-1]))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths};dep_hashes={str(p):sha256(p.read_bytes()).hexdigest() for p in dependencies}
    baseline_dir=ROOT/'data/tests/sparse-pixels';baseline_elf=baseline_dir/'sparse-pixels.elf'
    baseline_report=json.loads((baseline_dir/'report.json').read_text());assert baseline_report['passed'] and sha256(baseline_elf.read_bytes()).hexdigest()==baseline_report['fixture_elf_sha256']
    assert all(sha256((ROOT/p).read_bytes()).hexdigest()==v for p,v in baseline_report['sources'].items())
    baseline_symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(baseline_elf)],text=True).splitlines() if len(p:=line.split())==3}
    with Emulator(args.emulator,baseline_elf.with_suffix('.uze'),directory/'baseline-sync') as emu:
        initialize(emu,baseline_symbols,rows[0]);baseline=trace_hsync(emu,baseline_symbols,'hsync_pulse')
    results=[];traces=[];mismatches=[];received=beam_pixels=0
    stream=bytes((i*73+(i>>3)*17+0x51)&255 for i in range(4096))
    for name,line,pal,palette,mask,path in rows:
        with Emulator(args.emulator,elf.with_suffix('.uze'),directory/name) as emu:
            source=initialize(emu,symbols,(name,line,pal,palette,mask,path),stream);a=lambda n:symbols[n]&4095
            t=trace_hsync(emu,symbols,'spy_sparse_prefetch_hsync');traces.append(t)
            assert t['cycles']==baseline['cycles'] and t['sync_edges']==baseline['sync_edges'],('Changed HSYNC',baseline,t)
            assert len(t['spi_read_cycles'])==9
            assert all(b-a==args.spacing for a,b in zip(t['spi_read_cycles'][:8],t['spi_read_cycles'][1:8]))
            assert t['spi_read_cycles'][-1]==146
            emu.command('VIDEO_BEAM ENABLE');row=expected(line,pal,palette,mask);expanded=bytes(v for x,v in enumerate(row) for _ in range(WIDTHS[x%8]))
            for repetition in range(2):
                if repetition:emu.command('RASTER_BREAK CLEAR');emu.frames(2)
                previous=None
                for y in range(240):
                    # The second tail receive is at clock1800. Sample SRAM
                    # after both receives, before the next line's SYNC. At
                    # 1819 the next multi-cycle instruction can cross SYNC
                    # and change the debugger's row before it tests the hit.
                    emu.command(f'RASTER_BREAK SET {y+9} 1810');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820')
                    assert bytes(beam['pixels'][299:1771])==expanded,(name,y,'Pixel output')
                    assert beam['pixels'][1771:1800]==[0]*29
                    if previous is not None:assert beam['line_start_abs']-previous==1820
                    previous=beam['line_start_abs'];beam_pixels+=256
                    actual=emu.memory('SRAM',a('spy_sparse_rx_bytes'),17);gold=stream[y*17:y*17+17]
                    if actual!=gold:mismatches.append(dict(name=name,repetition=repetition,y=y,actual=actual.hex(),expected=gold.hex()))
                    received+=17
                    if args.probe and mismatches:break
                if args.probe and mismatches:break
            assert emu.memory('SRAM',0x100,2048)==source
            assert emu.memory('SPIRAM',0x18000,len(stream))==stream
            results.append(dict(name=name,row_source=path));print(f'CHECK: prefetch timing/pixels {name}; data mismatches {len(mismatches)}',flush=True)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    assert dep_hashes=={p:sha256(Path(p).read_bytes()).hexdigest() for p in dep_hashes}
    report=dict(passed=not mismatches,scope=__doc__,spacing=args.spacing,capture_line_clock=1810,received_bytes_checked=received,beam_pixels=beam_pixels,
        sources=hashes,dependencies=dep_hashes,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),fixture_uze_sha256=sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),
        baseline_hsync=baseline,prefetch_hsync=traces[0],baseline_report_sha256=sha256((baseline_dir/'report.json').read_bytes()).hexdigest(),
        source_ram_preserved=True,external_stream_unchanged=True,full_field_streaming_implemented=False,audio_uart_integrated=False,
        physical_nes_geometry_qualified=False,mismatches=mismatches[:32],results=results)
    write_if_changed(directory/('probe.json' if args.probe else 'report.json'),json.dumps(report,indent=2)+'\n')
    if args.probe:print(f'PROBE: spacing {args.spacing}, data passed {not mismatches}, cycles/edges unchanged',flush=True)
    else:assert not mismatches,mismatches[:4]


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator');p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--build-only',action='store_true')
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--spacing',type=int,choices=(15,16,17,18),default=18)
    p.add_argument('--limit',type=int);p.add_argument('--probe',action='store_true');main(p.parse_args())
