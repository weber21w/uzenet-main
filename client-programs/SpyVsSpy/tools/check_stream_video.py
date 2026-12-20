#!/usr/bin/env python3
"""Verify the experimental native SPI-background / 4bpp RAM-tile raster.

Host-provided scenes are test fixtures only. This checks the scanout's full
picture, palettes, tile switches and SPI sequencing; game-side framebuffer
construction, shared-bus scheduling and hardware validation remain separate.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from PIL import Image
from audit_reference import picture
from check_fat import write_memory
from emulator import Emulator
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from nes_colors import NES_REFERENCE_RGB
from title_assets import dac as nes_dac
from check_raster256 import WIDTHS


def small_pairs(size=4):
    remaining=[list(range(size)) for _ in range(size)]
    stack=[0];path=[]
    while stack:
        node=stack[-1]
        if remaining[node]:stack.append(remaining[node].pop())
        else:path.append(stack.pop())
    path=bytes(path[::-1])
    assert len(path)==size*size+1 and path[0]==path[-1]==0
    return {(a|b<<(size.bit_length()-1)):i for i,(a,b) in enumerate(zip(path,path[1:]))},path


def build(args,directory):
    obj=directory/'obj';obj.mkdir(parents=True,exist_ok=True)
    kernel=Path(args.kernel).resolve()
    flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL',
           '-DSPY_SPI_VIDEO=1','-I..','-I'+str(kernel),'-include','../src/native_video_config.h','-x','assembler-with-cpp']
    sources={'video':kernel/'uzeboxVideoEngineCore.s','mixer':kernel/'soundMixerNull.s',
             'platform':ROOT/'src/platform.S','fixture':ROOT/'tests/stream_fixture.S',
             'background':ROOT/'src/stream_background.S','spiram':kernel/'spiram.s',
             'cells':ROOT/'src/stream_cells.S','sprites':ROOT/'src/stream_sprites.S'}
    objects=[]
    for name,path in sources.items():
        target=obj/(name+'.o')
        subprocess.run([args.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True)
        objects.append(str(target))
    elf=directory/'stream.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100',
                    '-T'+str(ROOT/'data/native-raster.ld'),*objects,'-o',str(elf)],check=True)
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../gameinfo.properties'],
                   cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return elf,symbols


def pack_cells(cells):
    assert len(cells)==960 and all(0<=c<60 for c in cells)
    return b''.join(sum(cells[i+j]<<(j*6) for j in range(4)).to_bytes(3,'little') for i in range(0,960,4))


def synthetic(kind):
    small,path=small_pairs();large,decode=small_pairs(16)
    dac=bytes(i*16 for i in range(16))
    background_palettes=[bytes([0,31+p*51,47+p*51,63+p*51]) for p in range(4)]
    palette=b''.join(bytes(p[path[i%16]] for i in range(256)) for p in background_palettes)
    palette+=bytes(dac[i] for i in decode[:256])
    ram=bytearray();ram_pixels=[]
    for tile in range(55):
        pixels=bytes(v for pair in range(32) for v in (((tile*32+pair)&15),((tile*32+pair)%256>>4)))
        ram_pixels.append(pixels)
        ram.extend(large[pixels[i]|pixels[i+1]<<4] for i in range(0,64,2))
    ram.extend(bytes([255])*32)
    cells=[]
    for ty in range(30):
        for tx in range(32):
            fg=kind=='ram' or kind=='mixed' and (tx+ty)%3==0
            cells.append((ty*32+tx)%55 if fg else 56+(tx+ty)%4)
    stream=bytearray();expected=bytearray()
    for y in range(240):
        for tx in range(32):
            cell=cells[y//8*32+tx]
            for half in range(2):
                value=(y*71+tx*13+half*149)&255
                stream.append(value)
                values=(path[value&15],path[(value&15)+1],path[value>>4],path[(value>>4)+1])
                if cell>=56:
                    expected.extend(background_palettes[cell-56][v] for v in values)
                else:
                    expected.extend(dac[ram_pixels[cell][(y%8)*8+half*4+j]] for j in range(4))
        stream.append((y*19+0xe7)&255)
    return bytes(palette),bytes(ram),pack_cells(cells),bytes(stream),bytes(expected)


def original_scene(rom,cpu,ppu,background_only=False):
    small,path=small_pairs();large,decode=small_pairs(16)
    tiles=chr_pixels(rom.chr)
    background,full,_=picture(tiles,cpu,ppu)
    if background_only: full=background
    universal=ppu[0x3f00]&63
    def dac(code): return 0 if code==universal else (code+1)*3
    colors=[universal]+sorted(set(full)-{universal})
    assert len(colors)<=16,('Foreground palette needs extension',len(colors))
    index={c:i for i,c in enumerate(colors)}
    bg_palettes=[bytes(dac(ppu[0x3f00+(p*4+v if v else 0)]&63) for v in range(4)) for p in range(4)]
    palettes=b''.join(bytes(p[path[i%16]] for i in range(256)) for p in bg_palettes)
    fg_colors=bytes(dac(c) for c in colors)+bytes(16-len(colors))
    palettes+=bytes(fg_colors[i] for i in decode[:256])
    base=0x2000+(cpu[0]&3)*1024
    cells=[];ram=bytearray()
    for ty in range(30):
        for tx in range(32):
            bg=bytes(background[(ty*8+y)*256+tx*8+x] for y in range(8) for x in range(8))
            pixels=bytes(full[(ty*8+y)*256+tx*8+x] for y in range(8) for x in range(8))
            if pixels!=bg:
                slot=len(ram)//32
                assert slot<55,('Scene needs more RAM tiles',slot+1)
                cells.append(slot)
                pixels=bytes(index[c] for c in pixels)
                ram.extend(large[pixels[i]|pixels[i+1]<<4] for i in range(0,64,2))
            else:
                attr=ppu[base+960+ty//4*8+tx//4]
                pal=attr>>(((ty&2)|((tx&2)>>1))*2)&3
                cells.append(56+pal)
    ram.extend(bytes(1760-len(ram))+bytes([255])*32)
    stream=bytearray()
    for y in range(240):
        for tx in range(32):
            tile=tiles[((cpu[0]>>4)&1)*256+ppu[base+y//8*32+tx]]
            values=[tile[y%8*8+x] if cpu[1]&8 and (tx or cpu[1]&2) else 0 for x in range(8)]
            for i in (0,4):
                stream.append(small[values[i]|values[i+1]<<2]|small[values[i+2]|values[i+3]<<2]<<4)
        stream.append(0xe7)
    return palettes,bytes(ram),pack_cells(cells),bytes(stream),bytes(dac(c) for c in full)


def main(args):
    directory=ROOT/'data/tests/stream-video';directory.mkdir(parents=True,exist_ok=True)
    source_names=('videoModeSpyStream/scanout.S','videoModeSpyStream/videoMode.def.h','src/native_video_config.h','src/platform.S',
                  'tests/stream_fixture.S','src/stream_config.h','src/stream_background.S','src/stream_sprites.S','src/stream_cells.S','tools/nes_colors.py',
                  'data/stream/packed-pair-encode.bin','data/stream/foreground-pair-indices.bin','data/stream/foreground-pair-encode.bin','data/stream/nes-dac.bin','data/stream/config.inc','tools/check_stream_video.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in source_names}
    elf,symbols=build(args,directory)
    assert symbols['ram_tiles']==0x800100 and symbols['palette']==0x800c00
    assert symbols['spy_stream_fg_wrap']==0x800d00
    assert symbols['spy_stream_bg_palettes']==0x800800
    assert symbols['__bss_end']<0x801040,('Stack headroom',hex(symbols['__bss_end']))
    cases=[(name,synthetic(name),None,None) for name in ('background','ram','mixed')]
    reference_hashes={}
    if args.reference:
        reference=Path(args.reference).resolve()
        metadata=json.loads((reference/'report.json').read_text())
        assert metadata['rom_sha256']==Rom.read(source_rom()).digest
        for name in sorted({Path(p).stem for p in metadata['captures']}):
            values=[]
            for ext in ('cpu','ppu'):
                path=name+'.'+ext;value=(reference/path).read_bytes()
                assert sha256(value).hexdigest()==metadata['captures'][path],path
                reference_hashes[path]=metadata['captures'][path];values.append(value)
            cases.append(('original-'+name,original_scene(Rom.read(source_rom()),*values),reference,None))
            cases.append(('native-background-'+name,original_scene(Rom.read(source_rom()),*values,background_only=True),reference,tuple(values)))
            cases.append(('native-scene-'+name,original_scene(Rom.read(source_rom()),*values),reference,(*values,True)))
    reports=[]
    for name,scene,reference_path,native_source in cases:
        palette,ram,cells,stream,expected=scene
        with Emulator(args.emulator,elf.with_suffix('.uze'),directory/name) as emu:
            emu.command(f"RUN_TO {symbols['stream_ready']//2}");emu.wait()
            def put(address,data):
                # CUzeBox exposes its physical SRAM array modulo $1000.
                while data:
                    count=min(len(data),0x1000-(address&4095))
                    write_memory(emu,'SRAM',address&4095,data[:count]);address+=count;data=data[count:]
            if native_source:
                cpu,ppu=native_source[:2]
                composite=len(native_source)>2 and native_source[2]
                write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
                write_memory(emu,'SPIRAM',0x10000,cpu[:2048])
                video=ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0])
                write_memory(emu,'SPIRAM',0x15000,video)
                put(symbols['stream_build_enable']&65535,bytes([3 if composite else 1]))
                put(symbols['stream_build_control']&65535,cpu[:2])
            else:
                put(symbols['spy_stream_cells']&65535,cells)
                write_memory(emu,'SPIRAM',0x16000,stream)
            emu.command(f"RUN_TO {symbols['stream_built']//2}");emu.wait()
            if native_source:
                assert emu.memory('SRAM',symbols['stream_build_status']&4095,1)==b'\0'
                if not composite: assert emu.memory('SRAM',symbols['spy_stream_cells']&4095,720)==cells
                assert emu.memory('SPIRAM',0x16000,15600)==stream
            if native_source and composite:
                expected=bytes(nes_dac(NES_REFERENCE_RGB[c]) for c in picture(chr_pixels(Rom.read(source_rom()).chr),cpu,ppu)[1])
            else:
                put(0x100,ram);put(0x800,palette)
            emu.command('VIDEO_BEAM ENABLE')
            previous=None;full=bytearray()
            for y in range(240):
                emu.command(f'RASTER_BREAK SET {y+9} 1800');emu.wait()
                beam=emu.command('VIDEO_BEAM READ 0 1820')
                row=expected[y*256:(y+1)*256]
                expanded=bytes(c for x,c in enumerate(row) for _ in range(WIDTHS[x%8]))
                actual=bytes(beam['pixels'][299:1771])
                if args.inspect:
                    changes=[(i,v) for i,v in enumerate(beam['pixels']) if i==0 or v!=beam['pixels'][i-1]]
                    scores=[(sum(a!=b for a,b in zip(beam['pixels'][at:at+1300],expanded[:1300])),at) for at in range(280,350)]
                    print(name,y,'cadence',None if previous is None else beam['line_start_abs']-previous,'alignment',min(scores),'changes',changes[:10],flush=True)
                else:
                    assert actual==expanded,(name,'beam',y,[(x,a,b) for x,(a,b) in enumerate(zip(actual,expanded)) if a!=b][:12])
                    assert beam['pixels'][1771:1800]==[0]*29,(name,'cutoff',y)
                    if previous is not None: assert beam['line_start_abs']-previous==1820,(name,'cadence',y,beam['line_start_abs']-previous)
                previous=beam['line_start_abs']
                offset=0
                for x in range(256):full.append(actual[offset+WIDTHS[x%8]//2]);offset+=WIDTHS[x%8]
                if args.inspect and y==10:break
            emu.command('RASTER_BREAK CLEAR')
            repeated=0
            if not args.inspect and name in ('background','ram','mixed','native-background-title','native-scene-title'):
                emu.frames(2)
                previous=None
                for y in range(240):
                    emu.command(f'RASTER_BREAK SET {y+9} 1800');emu.wait()
                    beam=emu.command('VIDEO_BEAM READ 0 1820')
                    expanded=bytes(c for x,c in enumerate(expected[y*256:(y+1)*256]) for _ in range(WIDTHS[x%8]))
                    assert bytes(beam['pixels'][299:1771])==expanded,(name,'repeat field',y)
                    assert beam['pixels'][1771:1800]==[0]*29,(name,'repeat cutoff',y)
                    if previous is not None: assert beam['line_start_abs']-previous==1820,(name,'repeat cadence',y)
                    previous=beam['line_start_abs']
                emu.command('RASTER_BREAK CLEAR')
                repeated=61440
            if not args.inspect:
                rgb=bytes(c for v in full for c in ((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*255//3))
                Image.frombytes('RGB',(256,240),rgb).save(directory/(name+'.png'))
                reports.append({'name':name,'actual_beam_pixels':len(full)+repeated,'first_active_frame_checked':True,'repeated_field_pixels':repeated,'distinct_dac_values':len(set(expected)),
                                'scene_inputs':'native AVR BG/OAM composition and palette binding' if native_source and composite else 'native AVR background conversion' if native_source else 'original verification capture' if reference_path else 'synthetic'})
                print('PASS:',name,len(full)+repeated,'AVR pixels',flush=True)
    if not args.inspect:
        assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
        report={'passed':True,'scope':__doc__,'sources':hashes,'elf_sha256':sha256(elf.read_bytes()).hexdigest(),
                'line_cycles':1820,'ram_tiles':55,'background_palette_banks':4,'foreground_colors':16,
                'all_256_foreground_pairs_exercised':True,
                'internal_static_end':hex(symbols['__bss_end']&65535),'stack_headroom_bytes':0x801100-symbols['__bss_end'],
                'reference_capture_sha256':reference_hashes,'rom_sha256':Rom.read(source_rom()).digest,
                'spi_framebuffer_bytes':15600,'picture':[256,240],'fixtures':reports,'gameplay_implemented':False}
        write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--inspect',action='store_true');p.add_argument('--reference')
    main(p.parse_args())
