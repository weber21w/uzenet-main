#!/usr/bin/env python3
"""Verify selected-cell composition and shared first-eight admission metadata.

Original ROM/CPU/PPU inputs drive native composition. Full corpus batches visit
every cell, comparing identity/opacity/ownership, palettes and admission to the
independent source-pixel model. Individual calls check retained workspace data,
cached/uncached equality and measured cost versus the existing whole-row path.
This primitive does not yet implement incremental field publication/gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from check_sparse import reference_line,packed
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    frames,bindings,rom_hash=corpus(args.reference)
    if args.match:frames=[r for r in frames if args.match in r['name']]
    if args.limit:frames=frames[:args.limit]
    assert frames
    tiles=chr_pixels(Rom.read(source_rom()).chr)
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/sparse_oam_cell.S','src/sparse_row_admit.S','src/sparse_patch_row.S','src/sparse_oam_line.S','src/sparse_encode.S',
        'tests/sparse_cell_fixture.S',str(kernel))
    elf,syms=build(args,'sparse-cell',sources,('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths=(*sources,'src/sparse_admit.h','src/sparse_line.S','src/sparse_config.h','src/resident_state.h',
        'src/ppu_config.h','src/storage_config.h','tests/mux_foreground_fixture.S','tools/check_sparse_cell.py',
        'tools/mux_native_inputs.py','tools/check_sparse.py','tools/check_fat.py','tools/mainloop_oracle.py',
        'tools/emulator.py','tools/sparse_format.py','tools/rom.py','data/storage.inc','data/stream/config.inc',
        'data/sparse/pair-encode.bin','data/SpyVsSpy.dat')
    hashes={p:h(ROOT/p) for p in paths}
    directory=elf.parent;run=directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    a=lambda n:syms[n]&65535
    assert a('mux_prepare_workspace')==0x400 and a('mux_prepare_lut')==0xb00 and a('__bss_end')<0x400
    guards=[]
    for symbol,size in (('mux_hot_guard',416),('mux_audio_guard',24)):
        guards.append((a(symbol),bytes((i*37+19)&255 for i in range(size))))
    for start,end in ((a('__bss_end'),0x400),(0x400+278,0x1000)):
        guards.append((start,bytes((i*53+7)&255 for i in range(end-start))))
    results=[];probes=[];row_probes=[];pixels=0
    seed=bytes((i*31+67)&255 for i in range(278))
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        def guarded():
            for address,data in guards:assert emu.memory('SRAM',address,len(data))==data,(hex(address),'Preserved allocation')
        def load_frame(frame):
            write_memory(emu,'SPIRAM',0x10000,frame['cpu'])
            write_memory(emu,'SPIRAM',0x15000,frame['video'])
        def ppu_for(frame):
            video=frame['video'];ppu=bytearray(16384)
            ppu[0x2000:0x2800]=video[:2048];ppu[0x3f00:0x3f20]=video[2048:2080]
            return ppu
        def metadata(cpu,y):
            height=16 if cpu[0]&32 else 8
            active=[i for i in range(64) if cpu[1]&16 and cpu[0x200+i*4]<y<cpu[0x200+i*4]+height+1][:8]
            return bytes([len(active),y,cpu[0]&32,cpu[1]&16,*active,*([255]*(8-len(active)))])
        stop('mux_prepare_ready');write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        for address,data in guards:write_memory(emu,'SRAM',address,data)
        for frame in frames:
            load_frame(frame);ppu=ppu_for(frame)
            field=bytearray();times=[]
            for start in (0,120):
                stop('mux_prepare_run')
                write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([0,*frame['cpu'][:2],start]))
                write_memory(emu,'SRAM',0x400,seed)
                write_memory(emu,'SRAM',a('spy_sparse_oam'),bytes([0xd7])*256)
                write_memory(emu,'SPIRAM',0x18000,bytes([0x97])*32768)
                external=emu.memory('SPIRAM',0,0x18000)
                stop('spy_cell_batch')
                before=emu.command('READ_REGS')
                return_pc=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
                emu.command(f'RUN_TO {return_pc}');emu.wait()
                after=emu.command('READ_REGS')
                assert after['regs'][24]==0 and after['regs'][22] | after['regs'][23]<<8==32760,frame['name']
                assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
                assert after['sp']==before['sp']+2
                times.append(after['cycle']-before['cycle'])
                stop('mux_prepare_done')
                actual=emu.memory('SPIRAM',0x18000,32768)
                assert actual[32760:]==bytes([0x97])*8
                gold=bytearray()
                for y in range(start,start+120):
                    flags,pal,admitted,_=reference_line(tiles,frame['cpu'],ppu,y)
                    gold+=flags+pal+bytes([admitted]);pixels+=256
                assert actual[:32760]==gold,(frame['name'],start,'Per-cell original identities/flags',
                    [(i,x,y) for i,(x,y) in enumerate(zip(actual,gold)) if x!=y][:12])
                table=emu.memory('SPIRAM',0x17000,120*12)
                assert table==b''.join(metadata(frame['cpu'],y) for y in range(start,start+120)),(frame['name'],start,'Native first-eight indices')
                assert emu.memory('SRAM',a('spy_sparse_admit'),12)==metadata(frame['cpu'],start+119)
                assert emu.memory('SRAM',a('spy_sparse_oam'),256)==frame['cpu'][0x200:0x300]
                assert emu.memory('SPIRAM',0,0x17000)==external[:0x17000]
                assert emu.memory('SPIRAM',0x175a0,0x18000-0x175a0)==external[0x175a0:]
                guarded();field+=gold
            output=directory/'fields'/(frame['name']+'.cells');write_if_changed(output,bytes(field))
            results.append(dict(name=frame['name'],source=frame['source'],source_sha256=frame['source_sha256'],
                archive=str(output.relative_to(ROOT)),archive_sha256=h(output),cells=7680,pixels=61440,batch_cycles=times))
            print(f"PASS: all 7680 native cached cells, {frame['name']}",flush=True)
            # Probe visible sprites, margins, palette boundaries and empty rows.
            probes_y=sorted({0,7,8,15,16,31,32,63,64,127,128,223,239})
            row_costs={}
            for y in probes_y:
                flags,pal,admitted,_=reference_line(tiles,frame['cpu'],ppu,y)
                cached_meta=metadata(frame['cpu'],y)
                baseline_cycles=admit_cycles=None
                for method,target in ((3,'spy_sparse_row_admit'),(2,'spy_sparse_oam_line')):
                    stop('mux_prepare_run')
                    write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([1,*frame['cpu'][:2],y]))
                    write_memory(emu,'SRAM',a('cell_column'),bytes([0,method]))
                    write_memory(emu,'SRAM',a('spy_sparse_admit'),bytes([0xd7])*12)
                    write_memory(emu,'SRAM',0x400,seed)
                    stop(target)
                    before=emu.command('READ_REGS')
                    return_pc=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
                    emu.command(f'RUN_TO {return_pc}');emu.wait()
                    after=emu.command('READ_REGS')
                    assert after['regs'][24]==0 and all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
                    if method==3:
                        admit_cycles=after['cycle']-before['cycle']
                        assert emu.memory('SRAM',a('spy_sparse_admit'),12)==cached_meta
                        assert emu.memory('SRAM',0x400,278)==seed
                    else:
                        baseline_cycles=after['cycle']-before['cycle']
                        packet=packed(flags)
                        assert after['regs'][22]==len(packet) and emu.memory('SRAM',0x400,len(packet))==packet
                    guarded();stop('mux_prepare_done')
                row_costs[y]=(baseline_cycles,admit_cycles)
                row_probes.append(dict(name=frame['name'],y=y,whole_row_cycles=baseline_cycles,admission_cycles=admit_cycles))
                for cell in [cell for cell in range(32) if probes_y[cell%len(probes_y)]==y]:
                    durations=[]
                    for method in (0,1):
                        stop('mux_prepare_run')
                        write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([1,*frame['cpu'][:2],y]))
                        write_memory(emu,'SRAM',a('cell_column'),bytes([cell,method]))
                        write_memory(emu,'SRAM',a('spy_sparse_admit'),cached_meta)
                        write_memory(emu,'SRAM',0x400,seed)
                        stop('spy_sparse_oam_cell_cached' if method==0 else 'spy_sparse_oam_cell')
                        emu.commands(f'WRITE_REG R{r} {(r*37+y*13+cell*19)&255}' for r in (*range(2,18),28,29))
                        before=emu.command('READ_REGS')
                        return_pc=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
                        emu.command(f'RUN_TO {return_pc}');emu.wait()
                        after=emu.command('READ_REGS')
                        assert after['regs'][24]==0 and after['regs'][22]==pal[cell//2] and after['regs'][23]==admitted
                        assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
                        assert after['sp']==before['sp']+2
                        durations.append(after['cycle']-before['cycle'])
                        actual=emu.memory('SRAM',0x400,278)
                        expected=bytearray(seed);expected[cell*8:cell*8+8]=flags[cell*8:cell*8+8]
                        expected[256+cell//2]=pal[cell//2];expected[276:278]=bytes([cell*8,admitted])
                        assert actual[:272]==expected[:272] and actual[276:]==expected[276:],(frame['name'],y,cell,method,'Retained pixels/selectors')
                        assert emu.memory('SRAM',a('spy_sparse_admit'),12)==cached_meta
                        guarded();stop('mux_prepare_done')
                    probes.append(dict(name=frame['name'],y=y,cell=cell,cached_cycles=durations[0],uncached_cycles=durations[1],
                        whole_row_cycles=baseline_cycles,admission_cycles=admit_cycles))
    assert hashes=={p:h(ROOT/p) for p in hashes} and all(h(p)==v for p,v in bindings.items())
    report=dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),cases=len(results),results=results,
        pixel_checks=pixels,cells_checked=len(results)*7680,individual_probes=len(probes),probes=probes,row_probes=row_probes,
        row_metadata_bytes=12,workspace_bytes=278,native_selected_cell_composition_implemented=True,
        native_row_admission_cache_implemented=True,incremental_field_publication_implemented=False,
        production_deadline_qualified=False,full_game_fit_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit or args.match else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--match');p.add_argument('--limit',type=int)
    main(p.parse_args())
