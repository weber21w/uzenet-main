#!/usr/bin/env python3
"""Verify lossless count-prefixed native repeat-field publication against ROM pixels.

The native producer reads live full source RAM and original cached NT/CHR/
palette, writes offsets/palette map/pixels and final header into one of two
bounded SPI fields. No active scanout, incremental renderer or deadline claim.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_sparse import scenes
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed

from repeat_frame_format import BASE,PAYLOAD,MAX_PAYLOAD as PIXEL_LIMIT,STRIDE,encode,expand,rows as packet_rows
from check_sparse_frame import expected_frame as legacy_reference


def expected_frame(tiles,cpu,ppu):
    legacy=legacy_reference(tiles,cpu,ppu)
    encoded=encode(legacy)
    assert expand(encoded)==legacy
    return encoded


def main(args):
    directory=ROOT/'data/tests/sparse-repeat-frame';directory.mkdir(parents=True,exist_ok=True)
    rom=Rom.read(source_rom());tiles=chr_pixels(rom.chr);all_rows,captures=scenes(rom,args.reference)
    rows=all_rows if args.all_frames else [r for r in all_rows if r[0] in ('synthetic-80-1e','synthetic-a0-1e','maximum-line-capacity','captured-title')]
    fixture=directory/'fixture.S';text=(ROOT/'tests/sparse_fixture.S').read_text()
    text=text.replace('    lds r22,sparse_control\n    lds r20,sparse_mask\n    lds r18,sparse_y\n    call spy_sparse_line',
        '    lds r22,sparse_y\n    lds r20,sparse_control\n    lds r18,sparse_mask\n    call spy_sparse_repeat_frame')
    # Fixture uses an absolute include so it stays rooted after relocation.
    text=text.replace('"../src/sparse_config.h"','"'+str(ROOT/'src/sparse_config.h')+'"')
    write_if_changed(fixture,text)
    sources=('src/sparse_repeat_frame.S','src/sparse_repeat.S','src/sparse_line.S','src/sparse_encode.S','src/sparse_palette.S',str(fixture.relative_to(ROOT)))
    kernel=Path(args.kernel).resolve()/'spiram.s';elf,symbols=build(args,'sparse-repeat-frame',(*sources,str(kernel)),('-Wl,-Tdata=0x800900',))
    paths=(*sources,'src/sparse_config.h','src/sparse_repeat_frame.h','src/resident_state.h','src/ppu_config.h','src/storage_config.h',
        'tools/check_sparse_repeat_frame.py','tools/check_sparse_frame.py','tools/repeat_frame_format.py','tools/repeat_format.py','tools/check_sparse.py','tools/sparse_format.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tests/sparse_fixture.S',
        'data/sparse/pair-encode.bin','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin','data/stream/nes-dac.bin','data/stream/config.inc')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths};hashes.update(captures)
    a=lambda name:symbols[name]&65535;payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();results=[]
    (directory/'emulator').mkdir(exist_ok=True)
    dump=directory/'emulator/coderom.bin'
    if not dump.exists():dump.symlink_to('/dev/null')
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('sparse_ready');write_memory(emu,'SPIRAM',0,payload);guards=[]
        for region,start,size in (('SRAM',a('sparse_lut_guard'),1025),('SRAM',a('sparse_guard'),16),
            ('SRAM',a('__bss_end'),0x1000-a('__bss_end')),('SPIRAM',len(payload),0x15000-len(payload)),
            ('SPIRAM',0x15824,256),('SPIRAM',BASE+2*STRIDE,0x20000-BASE-2*STRIDE)):
            data=bytes((i*73+(i>>8)+19)&255 for i in range(start,start+size));write_memory(emu,region,start,data);guards.append((region,start,data))
        write_memory(emu,'SPIRAM',BASE,bytes([0x97])*(STRIDE*2))
        for i,(name,cpu,ppu) in enumerate(rows):
            target=i%2;address=BASE+STRIDE*target;gold=expected_frame(tiles,cpu,ppu)
            write_memory(emu,'SRAM',0x100,cpu);video=ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0]);write_memory(emu,'SPIRAM',0x15000,video)
            old=emu.memory('SPIRAM',address,STRIDE);other=emu.memory('SPIRAM',BASE+STRIDE*(1-target),STRIDE)
            for replay in range(2):
                stop('sparse_run');write_memory(emu,'SRAM',a('sparse_workspace'),bytes([0x67])*278)
                write_memory(emu,'SRAM',a('sparse_kind'),bytes([0,cpu[0],cpu[1],target]))
                stop('spy_sparse_repeat_frame');before=emu.command('READ_REGS')
                stack=emu.memory('SRAM',(before['sp']+1)&4095,2);return_pc=int.from_bytes(stack,'big')
                if not i and not replay:
                    stop('spy_sparse_line');assert emu.memory('SPIRAM',address,1)==b'\0'
                    stop('spy_sparse_repeat_frame_publish');pending=emu.memory('SPIRAM',address,len(gold))
                    assert pending[:4]==bytes(4) and pending[4:]==gold[4:], 'Frame must be complete and invalid before publication'
                # STEP_OUT assumes SP+1/SP+2 still hold the return address.
                # At the publication label they hold saved GPRs, so retain
                # the actual caller PC observed at function entry instead.
                emu.command(f'RUN_TO {return_pc}');emu.wait();after=emu.command('READ_REGS')
                assert after['regs'][24]==0 and (after['regs'][22]|after['regs'][23]<<8)==len(gold),(name,'Status/length')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(name,'ABI',r)
                assert after['regs'][1]==0;elapsed=after['cycle']-before['cycle'];stop('sparse_done')
                actual=emu.memory('SPIRAM',address,STRIDE)
                assert actual[:len(gold)]==gold,(name,'Native field',[(j,x,y) for j,(x,y) in enumerate(zip(actual,gold)) if x!=y][:16])
                assert actual[len(gold):]==old[len(gold):] and emu.memory('SPIRAM',BASE+STRIDE*(1-target),STRIDE)==other
                assert emu.memory('SRAM',0x100,2048)==cpu and emu.memory('SPIRAM',0x15000,2084)==video
            legacy=legacy_reference(tiles,cpu,ppu)
            assert expand(actual[:len(gold)])==legacy,(name,'Lossless original field')
            row_packets=list(packet_rows(actual[:len(gold)],2))
            archive=directory/'fields'/(name+'.bin');write_if_changed(archive,actual[:len(gold)])
            results.append(dict(name=name,buffer=target,frame_bytes=len(gold),payload_bytes=len(gold)-PAYLOAD,
                native_function_cycles=elapsed,frame_sha256=sha256(gold).hexdigest(),
                legacy_payload_bytes=len(legacy)-PAYLOAD,compressed_rows=sum(row[:4]==b'\xff'*4 for row,pal in row_packets),
                legacy_frame_sha256=sha256(legacy).hexdigest(),payload_sha256=sha256(actual[PAYLOAD:len(gold)]).hexdigest(),native_field_archive=str(archive.relative_to(ROOT))))
            print(f'PASS: native repeat field {name}, {len(gold)} bytes, {elapsed} clocks',flush=True)
        for target in (2,255):
            old=emu.memory('SPIRAM',BASE,STRIDE*2);stop('sparse_run')
            write_memory(emu,'SRAM',a('sparse_kind'),bytes([0,0,0,target]));stop('sparse_done')
            assert emu.memory('SRAM',a('sparse_status'),2)==bytes([2,0]) and emu.memory('SPIRAM',BASE,STRIDE*2)==old
        assert emu.memory('SPIRAM',0,len(payload))==payload
        assert emu.memory('SRAM',0x100,2048)==rows[-1][1][:2048]
        for region,start,data in guards:assert emu.memory(region,start,len(data))==data,('Guard',region,hex(start))
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,frames=len(rows),native_calls=len(rows)*2,
        format_version=2,rows=len(rows)*240,length_prefix_bytes_per_row=1,maximum_packet_bytes=100,source_ram_bytes=2048,line_workspace_bytes=278,lookup_area_bytes_reserved=1025,
        frame_base=BASE,frame_bytes_reserved=STRIDE,two_buffers_end=BASE+2*STRIDE,remaining_spi_bytes_after_buffers=0x20000-BASE-2*STRIDE,
        maximum_payload_bytes=PIXEL_LIMIT,header_offset_palette_bytes=PAYLOAD,sources=hashes,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),fixture_uze_sha256=sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),
        kernel_spiram_sha256=sha256(kernel.read_bytes()).hexdigest(),
        snapshot_replay_verified=True,other_buffer_and_source_unchanged=True,raw_oam_cache_preserved=True,
        first_frame_invalidated_before_composition=True,first_frame_complete_before_magic_publication=True,
        lossless_original_field_reconstruction=True,live_repeat_reader_implemented=False,active_scanout_implemented=False,incremental_rendering_implemented=False,production_deadline_qualified=False,results=results)
    write_if_changed(directory/('report.json' if args.all_frames else 'selected-report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: native repeat field pipeline {len(rows)} frames with replay')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference');p.add_argument('--all-frames',action='store_true');main(p.parse_args())
