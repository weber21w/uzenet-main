#!/usr/bin/env python3
"""Verify published-field metadata and cached colors through actual AVR pixels.

Two selected field rows are loaded before scanout and repeated. Live PPU colors
are deliberately stale. This is not active streaming or gameplay integration.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from build_field_pair_video import build
from check_fat import write_memory
from check_pair_receiver import pairs
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from check_sparse_schedule import expected as metadata
from emulator import Emulator
from generate_pair_scanline import WIDTHS
from rom import ROOT,write_if_changed


def field_inputs(args):
    archives=sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin'));assert len(archives)==23
    rows=[(p.stem,p,p.read_bytes()) for p in archives]
    if args.limit:rows=rows[:args.limit]
    else:
        p=archives[0];gray=bytearray(p.read_bytes());gray[6]|=1;rows.append((p.stem+'-grayscale',p,bytes(gray)))
    return archives,rows


def row_buffers(raw,lines):
    return pairs(lines[0])+pairs(lines[1])


def main(args):
    directory,elf,symbols,dependencies=build(args)
    if args.build_only:print(f'Built cached-field pixel qualification: {elf.with_suffix(".uze")}');return
    assert args.emulator
    archives,rows=field_inputs(args)
    paths=('src/sparse_schedule.S','src/sparse_schedule.h','src/sparse_palette_cache.S','tests/field_pair_video_fixture.S',
        'tools/check_cached_field_video.py','tools/build_field_pair_video.py','tools/check_sparse_schedule.py','tools/check_pair_receiver.py',
        'tools/check_sparse.py','tools/check_sparse_pixel_kernel.py','tools/sparse_format.py','tools/nes_colors.py','tools/title_assets.py','tools/emulator.py',
        *(str(p.relative_to(ROOT)) for p in archives),*(str(row[1].relative_to(ROOT)) for row in rows))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths};dep_hashes={str(p):sha256(p.read_bytes()).hexdigest() for p in dependencies}
    a=lambda n:symbols[n]&65535;source=bytes((i*73+19)&255 for i in range(2048))
    cache_bytes=getattr(args,'cache_bytes',246);colors_offset=getattr(args,'colors_offset',210);mask_offset=getattr(args,'mask_offset',243)
    palette_results=[];results=[];beam_pixels=0;stale=bytes([0x2d])*32
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'palettes') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('field_video_ready');write_memory(emu,'SRAM',0x100,source)
        external=bytes((i*73+(i>>3)*17+0x51)&255 for i in range(0x20000));write_memory(emu,'SPIRAM',0,external)
        last_lut=bytes((i*53+7)&255 for i in range(1025));write_memory(emu,'SRAM',a('spy_pair_lut'),last_lut)
        palettes=[(bytes((offset+i*17)&255 for i in range(32)),mask) for offset in range(64) for mask in (0,1)]
        palettes += [(bytes(range(32)),mask) for mask in (32,64,96,128,160,192,224,255)]
        if args.limit:palettes=palettes[:4]+palettes[-1:]
        for colors,mask in palettes:
            stop('field_video_run');cache=bytearray((i*31+11)&255 for i in range(cache_bytes));cache[colors_offset:colors_offset+32]=colors;cache[mask_offset]=mask
            write_memory(emu,'SRAM',a('field_video_cache'),cache);write_memory(emu,'SRAM',a('field_video_kind'),bytes([1]))
            stop('spy_sparse_palette_cache');emu.commands([f'WRITE_REG R{r} {(r*37+mask)&255}' for r in (*range(2,18),28,29)])
            before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(1,18),28,29):assert before['regs'][r]==after['regs'][r],('Palette ABI',r)
            stop('field_video_done');status=emu.memory('SRAM',a('field_video_status'),1)[0]
            if mask&224:assert status==1 and emu.memory('SRAM',a('spy_pair_lut'),1025)==last_lut
            else:
                last_lut=palette_lut(colors,mask);assert status==0 and emu.memory('SRAM',a('spy_pair_lut'),1025)==last_lut
            assert emu.memory('SRAM',a('field_video_cache'),cache_bytes)==cache
            palette_results.append(dict(mask=mask,status=status,function_cycles=after['cycle']-before['cycle']))
        assert emu.memory('SRAM',0x100,2048)==source and emu.memory('SPIRAM',0,len(external))==external
    for index,(name,path,raw) in enumerate(rows):
        frame=index%2;address=0x15924+frame*21022;offsets=struct.unpack_from('<241H',raw,64)
        y=max(range(0,240,2),key=lambda n:max(offsets[n+1]-offsets[n],offsets[n+2]-offsets[n+1]))
        lines=[raw[606+offsets[n]:606+offsets[n+1]] for n in (y,y+1)]
        pal=raw[546+y//16*4:550+y//16*4];colors=raw[16:48];mask=raw[6];gold,_=metadata(raw)
        with Emulator(args.emulator,elf.with_suffix('.uze'),directory/name) as emu:
            def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
            stop('field_video_ready');write_memory(emu,'SRAM',0x100,source)
            emu.command(f'BREAK SET {symbols["field_video_done"]//2}')
            write_memory(emu,'SRAM',a('field_video_kind'),bytes([0,frame,y]))
            write_memory(emu,'SPIRAM',address,raw);write_memory(emu,'SPIRAM',0x15800,stale)
            seed=bytes((i*53+7)&255 for i in range(1025));write_memory(emu,'SRAM',a('spy_pair_lut'),seed)
            stop('spy_sparse_palette_cache');assert emu.memory('SRAM',a('field_video_cache'),cache_bytes)==gold
            if mask&224:
                stop('field_video_done');assert emu.memory('SRAM',a('field_video_status'),1)==b'\1'
                assert emu.memory('SRAM',a('spy_pair_lut'),1025)==seed
                results.append(dict(name=name,source=str(path.relative_to(ROOT)),unsupported_emphasis=True,beam_pixels=0))
                continue
            stop('field_video_expanded')
            # The emulator exposes a raw PC with wrap bits after backward
            # branches; debugger commands compare the 15-bit word address.
            assert emu.command('READ_REGS')['pc']&0x7fff==symbols['field_video_expanded']//2,(name,'Field preparation error',emu.memory('SRAM',a('field_video_status'),1).hex())
            decoded=row_buffers(raw,lines)
            assert emu.memory('SRAM',a('spy_pair_workspace'),256)==decoded
            assert emu.memory('SRAM',a('field_video_lengths'),2)==bytes(map(len,lines))
            assert emu.memory('SRAM',a('spy_pair_lut'),1025)==palette_lut(colors,mask)
            assert emu.memory('SRAM',a('spy_pair_palpacked'),4)==pal
            stop('field_video_armed');emu.command('VIDEO_BEAM ENABLE')
            beams=[bytes(v for x,v in enumerate(expected(line,pal,colors,mask)) for _ in range(WIDTHS[x%8])) for line in lines]
            row_checks=getattr(args,'row_limit_for',{}).get(name,240)
            for repeat in range(2):
                if repeat:emu.command('RASTER_BREAK CLEAR');emu.frames(2)
                previous=None
                for n in range(row_checks):
                    emu.command(f'RASTER_BREAK SET {n+9} 1800');emu.wait();data=emu.command('VIDEO_BEAM READ 0 1820')
                    assert bytes(data['pixels'][299:1771])==beams[n&1],(name,n,'Published-field colors/pixels')
                    assert data['pixels'][1771:1800]==[0]*29
                    if previous is not None:assert data['line_start_abs']-previous==1820
                    previous=data['line_start_abs'];beam_pixels+=256
            assert emu.memory('SRAM',a('field_video_cache'),cache_bytes)==gold
            assert emu.memory('SRAM',0x100,2048)==source and emu.memory('SPIRAM',0x15800,32)==stale
            assert emu.memory('SPIRAM',address,len(raw))==raw
            results.append(dict(name=name,source=str(path.relative_to(ROOT)),source_y=y,raw_lengths=list(map(len,lines)),
                metadata_sha256=sha256(gold).hexdigest(),beam_pixels=row_checks*512,rows_checked_per_field=row_checks,unsupported_emphasis=False))
            print(f'PASS: cached published-field pixels {name}',flush=True)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    assert dep_hashes=={p:sha256(Path(p).read_bytes()).hexdigest() for p in dep_hashes}
    report=dict(passed=True,scope=__doc__,sources=hashes,dependencies=dep_hashes,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),fixture_uze_sha256=sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),
        source_native_fields=len(archives),palette_cases=len(palette_results),beam_pixels=beam_pixels,
        metadata_cache_bytes=cache_bytes,live_ppu_palette_deliberately_stale=True,cache_and_source_preserved=True,external_fields_unchanged=True,
        full_field_streaming_implemented=False,emphasis_calibration_implemented=False,gameplay_integrated=False,
        palette_results=palette_results,results=results)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator');p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);p.add_argument('--build-only',action='store_true');main(p.parse_args())
