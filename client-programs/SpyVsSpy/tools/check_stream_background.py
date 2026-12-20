#!/usr/bin/env python3
"""Check native background conversion against original-ROM pixel semantics.

The AVR consumes live source nametables, effective PPU mask/control and the
cached ROM's extracted CHR. Expected pixels/stream are independently decoded
on the host. No per-room screen or reference capture is a game build input.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from check_fat import write_memory
from check_stream_video import build,original_scene
from emulator import Emulator
from rom import ROOT,Rom,source_rom,write_if_changed


def cases(rom,reference):
    rows=[]
    for bank in range(2):
        for nt in range(4):
            for mask in (0,8,24,30):
                cpu=bytearray(65536);cpu[0]=128|bank*16|nt;cpu[1]=mask
                for i in range(0x200,0x300,4):cpu[i]=240
                ppu=bytearray(16384)
                for page in range(2):
                    start=0x2000+page*1024
                    ppu[start:start+960]=bytes((i*37+page*103)&255 for i in range(960))
                    ppu[start+960:start+1024]=bytes((i*53+page*79)&255 for i in range(64))
                    ppu[start+2048:start+3072]=ppu[start:start+1024]
                ppu[0x3f00:0x3f10]=bytes([15,0,16,32,15,1,17,33,15,2,18,34,15,3,19,35])
                ppu[0x3f10:0x3f20]=bytes([15])*16
                rows.append((f'chr{bank}-nt{nt}-mask{mask}',bytes(cpu),bytes(ppu)))
    hashes={}
    if reference:
        path=Path(reference).resolve();metadata=json.loads((path/'report.json').read_text())
        assert metadata['rom_sha256']==rom.digest
        for name in sorted({Path(p).stem for p in metadata['captures']}):
            values=[]
            for ext in ('cpu','ppu'):
                p=name+'.'+ext;v=(path/p).read_bytes()
                assert sha256(v).hexdigest()==metadata['captures'][p]
                hashes[p]=metadata['captures'][p];values.append(v)
            rows.append(('original-'+name,*values))
    return rows,hashes


def main(args):
    rom=Rom.read(source_rom());rows,capture_hashes=cases(rom,args.reference)
    directory=ROOT/'data/tests/stream-background';directory.mkdir(parents=True,exist_ok=True)
    paths=('src/stream_background.S','src/stream_config.h','tests/stream_fixture.S','tools/check_stream_background.py',
           'tools/check_stream_video.py','data/stream/packed-pair-encode.bin','data/stream/config.inc')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,directory)
    payload=(ROOT/'data/SpyVsSpy.dat').read_bytes()
    reports=[]
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def address(name):return symbols[name]&4095
        emu.command(f"RUN_TO {symbols['stream_ready']//2}");emu.wait()
        write_memory(emu,'SPIRAM',0,payload)
        guards=[]
        for start,end in ((len(payload),0x15000),(0x15824,0x16000),(0x19cf0,0x20000)):
            data=bytes((i*31+(i>>7)*19)&255 for i in range(start,end))
            write_memory(emu,'SPIRAM',start,data);guards.append((start,data))
        write_memory(emu,'SRAM',address('stream_build_enable'),b'\2')
        internal_guards=[]
        for start,size in ((0x130,0x6d0),(0xc00,256),(symbols['spy_stream_rows']&4095,0x1000-(symbols['spy_stream_rows']&4095)),(0,18)):
            data=bytes((i*43+17)&255 for i in range(start,start+size))
            write_memory(emu,'SRAM',start,data);internal_guards.append((start,data))
        for index,(name,cpu,ppu) in enumerate(rows):
            if index:
                emu.command(f"RUN_TO {symbols['stream_ready']//2}");emu.wait()
            _,_,expected_cells,expected_stream,_=original_scene(rom,cpu,ppu,background_only=True)
            video=ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0])
            write_memory(emu,'SPIRAM',0x15000,video)
            write_memory(emu,'SRAM',address('stream_build_control'),cpu[:2])
            emu.command(f"RUN_TO {symbols['spy_stream_background']//2}");emu.wait()
            old=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait()
            new=emu.command('READ_REGS')
            assert new['regs'][24]==0,(name,'status')
            assert new['regs'][1]==0,(name,'r1')
            for register in (*range(2,18),28,29):assert old['regs'][register]==new['regs'][register],(name,'ABI',register)
            emu.command(f"RUN_TO {symbols['stream_built']//2}");emu.wait()
            actual=emu.memory('SPIRAM',0x16000,15600)
            assert actual==expected_stream,(name,'stream',[(hex(i),a,b) for i,(a,b) in enumerate(zip(actual,expected_stream)) if a!=b][:16])
            actual_cells=emu.memory('SRAM',address('spy_stream_cells'),720)
            assert actual_cells==expected_cells,(name,'attributes',[(hex(i),a,b) for i,(a,b) in enumerate(zip(actual_cells,expected_cells)) if a!=b][:16])
            assert emu.memory('SPIRAM',0x15000,2084)==video,(name,'source video changed')
            for start,data in internal_guards:
                assert emu.memory('SRAM',start,len(data))==data,(name,'internal scratch boundary',hex(start))
            reports.append({'name':name,'avr_cycles':new['cycle']-old['cycle'],'control':cpu[0],'mask':cpu[1]})
            print('PASS: native streamed background',index+1,'/',len(rows),name,flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for start,data in guards:assert emu.memory('SPIRAM',start,len(data))==data,('SPI guard',hex(start))
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    report={'passed':True,'scope':__doc__,'sources':hashes,'rom_sha256':rom.digest,'elf_sha256':sha256(elf.read_bytes()).hexdigest(),
            'reference_capture_sha256':capture_hashes,'cases':len(reports),'bytes_compared_per_case':18404,
            'all_chr_banks_and_tiles_checked':True,'all_nametable_selectors_checked':True,
            'disabled_background_and_left_clipping_checked':True,'call_saved_abi_checked':True,
            'internal_scratch_boundaries_checked':True,
            'spi_guards_and_source_asset_cache_unchanged':True,'results':reports}
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference')
    main(p.parse_args())
