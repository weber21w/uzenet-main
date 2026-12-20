#!/usr/bin/env python3
"""Check write-first SPI v2 packet preparation feeding actual native pixels.

The native fixture loads two selected rows before enabling scanout, then repeats
them. No host-installed metadata/row bytes are used. Active streaming is absent.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from build_pipeline_field_video import build
from check_fat import write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from check_repeat_view import view
from emulator import Emulator
from generate_sparse_scanline import WIDTHS
from repeat_frame_format import BASE,STRIDE,rows
from repeat_format import expand
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    directory,elf,symbols,dependencies=build(args);a=lambda n:symbols[n]&65535
    archives=sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'));assert len(archives)==23
    selected=archives[:1] if args.quick else archives
    paths=('tools/check_pipeline_field_video.py','tools/build_pipeline_field_video.py','tools/check_repeat_view.py','tools/check_sparse.py',
           'tools/check_sparse_pixel_kernel.py','tools/nes_colors.py','tools/title_assets.py','tools/sparse_format.py',
           'tools/repeat_format.py','tools/repeat_frame_format.py','tools/check_fat.py','tools/emulator.py',
           'tools/generate_packed_scanline.py','tools/generate_repeat_scanline.py','tools/generate_sparse_scanline.py',
           'data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin','data/stream/nes-dac.bin',*(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:h(ROOT/p) for p in paths};deps={str(p):h(p) for p in dependencies}
    source=bytes((i*73+19)&255 for i in range(2048));seed=bytes((i*53+7)&255 for i in range(1025));results=[];pixels=0
    for path in selected:
        raw=path.read_bytes();packets=list(rows(raw,2))
        y=max(range(0,240,2),key=lambda y:max(len(packets[y][0]),len(packets[y+1][0])))
        for field in (0,1):
            name=path.stem+'-'+str(field);run=directory/name;run.mkdir(parents=True,exist_ok=True)
            dump=run/'coderom.bin'
            if not dump.exists():dump.symlink_to('/dev/null')
            with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
                def stop(label):
                    emu.command(f'RUN_TO {symbols[label]//2}');emu.wait();assert emu.command('READ_REGS')['pc']&0x7fff==symbols[label]//2
                stop('field_video_ready');write_memory(emu,'SRAM',0x100,source);write_memory(emu,'SRAM',0x900,seed)
                initial=bytes((i*53+19)&255 for i in range(278));write_memory(emu,'SRAM',a('spy_packed_rows'),initial)
                write_memory(emu,'SRAM',a('field_video_cache'),bytes([0x97])*96)
                write_memory(emu,'SRAM',a('field_video_frame'),bytes([field,y]))
                base=BASE+STRIDE*field;write_memory(emu,'SPIRAM',base,raw)
                stale=bytes([0x2d])*32;write_memory(emu,'SPIRAM',0x15800,stale)
                if raw[6]&224:
                    stop('field_video_done');assert emu.memory('SRAM',a('field_video_status'),1)==b'\1'
                    assert emu.memory('SRAM',0x900,1025)==seed and emu.memory('SRAM',a('spy_packed_rows'),278)==initial
                    results.append(dict(name=name,source=str(path.relative_to(ROOT)),field=field,rows=0,unsupported_emphasis=True));continue
                stop('field_video_armed')
                assert emu.memory('SRAM',a('field_video_cache'),96)==view(raw)
                assert emu.memory('SRAM',0x900,1025)==palette_lut(raw[16:48],raw[6])
                working=bytearray(initial)
                for slot in range(2):working[slot*128:slot*128+len(packets[y+slot][0])]=packets[y+slot][0]
                pal=raw[546+y//16*4:550+y//16*4]
                working[256:272]=bytes(9+((pal[i//4]>>(i%4*2))&3) for i in range(16));working[272:276]=pal
                working[276:278]=bytes(len(packets[y+slot][0]) for slot in range(2))
                assert emu.memory('SRAM',a('spy_packed_rows'),278)==working,(name,'Native packet/palette preparation')
                emu.command('VIDEO_BEAM ENABLE');previous=None
                for display_y in (0,1,16,17,238,239):
                    emu.command(f'RASTER_BREAK SET {display_y+9} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820')
                    logical=expected(expand(packets[y+display_y%2][0]),pal,raw[16:48],raw[6])
                    target=bytes(v for x,v in enumerate(logical) for _ in range(WIDTHS[x%8]))
                    assert bytes(beam['pixels'][299:1771])==target,(name,display_y,'Native prepared SPI beam')
                    assert beam['pixels'][1771:1800]==[0]*29
                    if previous is not None:assert beam['line_start_abs']-previous[1]==(display_y-previous[0])*1820
                    previous=(display_y,beam['line_start_abs']);pixels+=256
                assert emu.memory('SRAM',a('field_video_cache'),96)==view(raw) and emu.memory('SRAM',0x100,2048)==source
                assert emu.memory('SPIRAM',base,len(raw))==raw and emu.memory('SPIRAM',0x15800,32)==stale
                results.append(dict(name=name,source=str(path.relative_to(ROOT)),field=field,source_y=y,rows=6,
                                    packet_bytes=[len(packets[y+s][0]) for s in range(2)],unsupported_emphasis=False))
            print(f'PASS: native SPI view/packet/palette pixels {name}',flush=True)
    assert hashes=={p:h(ROOT/p) for p in paths} and deps=={p:h(p) for p in deps}
    report=dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
                results=results,beam_pixels=pixels,prepared_native_fields=len(selected),native_preparation_calls=len(results),
                rows_loaded_per_success=2,rows_checked_per_success=6,view_bytes=96,source_ram_bytes_preserved=2048,
                native_view_packet_palette_preparation=True,live_ppu_palette_deliberately_stale=True,active_spi_streaming_implemented=False,
                gameplay_integrated=False,production_deadline_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--quick',action='store_true');main(p.parse_args())
