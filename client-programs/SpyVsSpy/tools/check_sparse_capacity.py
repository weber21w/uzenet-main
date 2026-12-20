#!/usr/bin/env python3
"""Attain the native 100-byte line bound with an opaque original-ROM CHR row.

Uses the built sparse fixture without rebuilding. Eight disjoint sprite bands
each produce sixteen 4bpp cells on one verified row, covering 128 distinct
field cells. This is a capacity witness, not a field deadline or scanout test.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_sparse import reference_line,packed
from check_fat import write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed


def main(args):
    directory=ROOT/'data/tests/sparse';elf=directory/'sparse.elf';rom=Rom.read(source_rom());tiles=chr_pixels(rom.chr)
    tile,row=next((i,y) for i,t in enumerate(tiles) for y in range(8) if all(t[y*8:y*8+8]))
    cpu=bytearray((i*73+17)&255 for i in range(2048));control=128|((tile//256)<<3);mask=20;cpu[:2]=bytes([control,mask])
    for i in range(64):cpu[0x200+i*4:0x204+i*4]=bytes([i//8*24+7,tile&255,i&3,7+i%8*16])
    ppu=bytearray(16384);ppu[0x3f00:0x3f20]=bytes(range(32));payload=(ROOT/'data/SpyVsSpy.dat').read_bytes()
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    files=(elf,ROOT/'src/sparse_line.S',ROOT/'src/sparse_encode.S',ROOT/'src/sparse_config.h',ROOT/'tests/sparse_fixture.S',
        ROOT/'tools/check_sparse.py',ROOT/'tools/sparse_format.py',Path(__file__),ROOT/'data/sparse/pair-encode.bin')
    hashes={str(p.relative_to(ROOT)):sha256(p.read_bytes()).hexdigest() for p in files}
    a=lambda name:symbols[name]&65535;results=[];cells=set()
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'capacity-emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('sparse_ready');write_memory(emu,'SPIRAM',0,payload);write_memory(emu,'SRAM',0x100,cpu)
        stale=bytes([0x5a])*2048;write_memory(emu,'SPIRAM',0x10000,stale)
        video=ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([mask,0,0,0]);write_memory(emu,'SPIRAM',0x15000,video)
        guard=bytes((i*31+7)&255 for i in range(16));write_memory(emu,'SRAM',a('sparse_guard'),guard)
        for band in range(8):
            y=band*24+8+row;expected,palettes,admitted,_=reference_line(tiles,cpu,ppu,y);gold=packed(expected)
            assert len(gold)==100 and int.from_bytes(gold[:4],'little').bit_count()==16 and admitted==8
            stop('sparse_run');write_memory(emu,'SRAM',a('sparse_workspace'),bytes([0xa7])*278)
            write_memory(emu,'SRAM',a('sparse_kind'),bytes([0,control,mask,y]))
            stop('spy_sparse_line_composed');assert emu.memory('SRAM',a('sparse_workspace'),256)==expected
            stop('sparse_done')
            assert emu.memory('SRAM',a('sparse_status'),2)==bytes([0,100])
            out=emu.memory('SRAM',a('sparse_workspace'),278)
            assert out[:100]==gold and out[100:256]==expected[100:] and out[256:272]==palettes and out[276:278]==bytes([100,8])
            assert emu.memory('SRAM',a('sparse_guard'),16)==guard
            cells.update((x//8,y//8) for x,v in enumerate(expected) if v&15>=4)
            results.append(dict(y=y,bytes=100,composite_cells=16,encoded_sha256=sha256(gold).hexdigest()))
        assert len(cells)==128
        assert emu.memory('SRAM',0x100,2048)==cpu and emu.memory('SPIRAM',0x10000,2048)==stale
        assert emu.memory('SPIRAM',0,len(payload))==payload and emu.memory('SPIRAM',0x15000,2084)==video
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,original_chr_tile=tile,original_chr_row=row,
        original_chr_source_offset=(tile//256)*4096+(tile%256)*16,verified_rows=8,pixels=2048,
        maximum_line_bytes=100,distinct_field_cells=128,sources=hashes,results=results,scanout_implemented=False,production_deadline_qualified=False)
    write_if_changed(directory/'capacity.json',json.dumps(report,indent=2)+'\n')
    print('PASS: native 100-byte sparse line bound, 128 distinct field cells, original CHR only')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
