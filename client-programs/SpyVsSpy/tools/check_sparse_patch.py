#!/usr/bin/env python3
"""Verify native retained-row patches across original-ROM scene transitions.

Host-computed dirty masks are verification inputs. Native code prepares source
sprite admission once, updates only selected cells, and optionally repacks the
retained row. This is incremental row composition, not native dirty tracking,
complete field publication, source gameplay timing or a render deadline.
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
    by_name={r['name']:r for r in frames}
    pairs=[('captured-after-a',name) for name in ('captured-after-a','captured-right-120','captured-down-120','captured-left-120')]
    pairs += [(name,'captured-after-a') for name in ('captured-right-120','captured-down-120','captured-left-120')]
    pairs += [('captured-title','captured-after-start'),('captured-after-start','captured-after-second-start'),
        ('synthetic-80-1e','synthetic-91-1e'),('synthetic-a0-1e','synthetic-b9-1e'),
        ('admission-1e','admission-18'),('admission-10','admission-00'),
        ('maximum-line-capacity','admission-1e'),('original-chr-oam-challenge','original-chr-oam-challenge')]
    if args.limit:pairs=pairs[:args.limit]
    tiles=chr_pixels(Rom.read(source_rom()).chr)
    def ppu(frame):
        raw=bytearray(16384);raw[0x2000:0x2800]=frame['video'][:2048];raw[0x3f00:0x3f20]=frame['video'][2048:2080]
        return raw
    pictures={r['name']:ppu(r) for r in frames}
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/sparse_patch_row.S','src/sparse_oam_cell.S','src/sparse_row_admit.S',
        'src/sparse_oam_line.S','src/sparse_encode.S','tests/sparse_cell_fixture.S',str(kernel))
    elf,syms=build(args,'sparse-patch',sources,('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths=(*sources,'src/sparse_admit.h','src/sparse_line.S','src/sparse_config.h','src/resident_state.h',
        'src/ppu_config.h','src/storage_config.h','tests/mux_foreground_fixture.S','tools/check_sparse_patch.py',
        'tools/mux_native_inputs.py','tools/check_sparse.py','tools/check_fat.py','tools/mainloop_oracle.py',
        'tools/emulator.py','tools/sparse_format.py','tools/rom.py','data/storage.inc','data/stream/config.inc',
        'data/sparse/pair-encode.bin','data/SpyVsSpy.dat')
    hashes={p:h(ROOT/p) for p in paths}
    directory=elf.parent;run=directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    a=lambda n:syms[n]&65535
    guard=bytes((i*53+19)&255 for i in range(0x1000-0x400-278))
    results=[];cells=0
    ys=(0,7,8,15,16,31,32,39,63,64,95,127,128,223,239)
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        stop('mux_prepare_ready');write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        write_memory(emu,'SRAM',0x400+278,guard)
        for old_name,new_name in pairs:
            old,new=by_name[old_name],by_name[new_name]
            write_memory(emu,'SPIRAM',0x10000,new['cpu']);write_memory(emu,'SPIRAM',0x15000,new['video'])
            write_memory(emu,'SRAM',a('spy_sparse_oam'),new['cpu'][0x200:0x300])
            external=emu.memory('SPIRAM',0,0x20000)
            for y in ys:
                old_flags,old_pal,old_admit,_=reference_line(tiles,old['cpu'],pictures[old_name],y)
                new_flags,new_pal,new_admit,_=reference_line(tiles,new['cpu'],pictures[new_name],y)
                dirty=sum(1<<cell for cell in range(32) if old_flags[cell*8:cell*8+8]!=new_flags[cell*8:cell*8+8] or old_pal[cell//2]!=new_pal[cell//2])
                if not dirty and old_admit!=new_admit:dirty=1
                initial=old_flags+old_pal+bytes([0x67])*4+bytes([248,old_admit])
                values=[]
                for method,target in ((4,'spy_sparse_patch_row'),(5,'spy_sparse_patch_encode')):
                    stop('mux_prepare_run')
                    write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([1,*new['cpu'][:2],y]))
                    write_memory(emu,'SRAM',a('cell_column'),bytes([0,method]))
                    write_memory(emu,'SRAM',a('spy_sparse_dirty_mask'),dirty.to_bytes(4,'little'))
                    meta_seed=bytes([0xd7])*12
                    write_memory(emu,'SRAM',a('spy_sparse_admit'),meta_seed)
                    write_memory(emu,'SRAM',0x400,initial)
                    stop(target)
                    emu.commands(f'WRITE_REG R{r} {(r*37+y*13+method*19)&255}' for r in (*range(2,18),28,29))
                    before=emu.command('READ_REGS')
                    return_pc=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
                    emu.command(f'RUN_TO {return_pc}');emu.wait()
                    after=emu.command('READ_REGS')
                    assert after['regs'][24]==0,(old_name,new_name,y,method,'status')
                    assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
                    assert after['sp']==before['sp']+2
                    actual=emu.memory('SRAM',0x400,278)
                    if method==4:
                        assert after['regs'][22]==dirty.bit_count()
                        assert actual[:272]==new_flags+new_pal,(old_name,new_name,y,'Retained row update')
                        if not dirty:
                            assert actual==initial and emu.memory('SRAM',a('spy_sparse_admit'),12)==meta_seed
                    else:
                        packet=packed(new_flags)
                        assert after['regs'][22]==len(packet) and actual[:len(packet)]==packet
                        assert actual[256:272]==new_pal
                    if dirty:
                        expected_scratch=(dirty.bit_length()-1)*8 if method==4 else len(packet)
                        assert actual[276:278]==bytes([expected_scratch,new_admit])
                    assert emu.memory('SRAM',a('spy_sparse_dirty_mask'),4)==dirty.to_bytes(4,'little')
                    assert emu.memory('SRAM',a('spy_sparse_oam'),256)==new['cpu'][0x200:0x300]
                    assert emu.memory('SRAM',0x400+278,len(guard))==guard
                    values.append(after['cycle']-before['cycle']);stop('mux_prepare_done')
                cells+=dirty.bit_count()
                results.append(dict(before=old_name,after=new_name,y=y,dirty_mask=dirty,updated_cells=dirty.bit_count(),
                    raw_patch_cycles=values[0],encoded_patch_cycles=values[1],new_packet_sha256=sha256(packed(new_flags)).hexdigest()))
            assert emu.memory('SPIRAM',0,0x20000)==external
            print(f'PASS: native retained rows {old_name} -> {new_name}',flush=True)
    assert hashes=={p:h(ROOT/p) for p in hashes} and all(h(p)==v for p,v in bindings.items())
    report=dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),pairs=len(pairs),cases=len(results),
        native_calls=len(results)*2,updated_cells_checked=cells,zero_mask_cases=sum(r['dirty_mask']==0 for r in results),results=results,
        native_retained_row_patch_implemented=True,native_dirty_tracking_implemented=False,
        incremental_field_publication_implemented=False,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--limit',type=int)
    main(p.parse_args())
