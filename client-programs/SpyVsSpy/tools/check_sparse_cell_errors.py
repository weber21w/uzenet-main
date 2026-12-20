#!/usr/bin/env python3
"""Verify invalid selected-cell, row-admission and cached-row arguments.

Bad dimensions and malformed cache headers/indices must reject before changing
retained pixels/selectors or admission metadata. This tests the stated API
guards, not arbitrary corruption/coherence of a caller's private OAM cache.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    frames,bindings,rom_hash=corpus(args.reference)
    frame,=[r for r in frames if r['name']=='admission-1e']
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/sparse_oam_cell.S','src/sparse_row_admit.S','src/sparse_patch_row.S',
        'src/sparse_oam_line.S','src/sparse_encode.S','tests/sparse_cell_fixture.S',str(kernel))
    elf,syms=build(args,'sparse-cell-errors',sources,('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths=(*sources,'src/sparse_admit.h','src/sparse_line.S','src/sparse_config.h','src/resident_state.h',
        'src/ppu_config.h','src/storage_config.h','tests/mux_foreground_fixture.S','tools/check_sparse_cell_errors.py',
        'tools/mux_native_inputs.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py',
        'data/storage.inc','data/stream/config.inc','data/sparse/pair-encode.bin','data/SpyVsSpy.dat')
    hashes={p:h(ROOT/p) for p in paths}
    directory=elf.parent;run=directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    valid=bytes([8,32,frame['cpu'][0]&32,16,*range(8)])
    cases=[]
    for y in range(240,256):
        for method in (0,1,3,4,5):cases.append((f'y-{y}-method-{method}',method,y,0,valid))
    for cell in range(32,256):
        for method in (0,1):cases.append((f'cell-{cell}-method-{method}',method,32,cell,valid))
    for name,offset,value in [('count9',0,9),('count255',0,255),('row',1,33),('height',2,32),
        ('height-other-bits',2,128),('enabled',3,0),('enable-other-bits',3,255),('first-index-range',4,64),
        ('last-index-range',11,255),('duplicate-index',5,0),('reversed-index',4,2)]:
        changed=bytearray(valid);changed[offset]=value
        cases.append((name,0,32,7,bytes(changed)))
    a=lambda n:syms[n]&65535
    seed=bytes((i*31+67)&255 for i in range(278))
    guard=bytes((i*53+19)&255 for i in range(0x1000-0x400-278))
    results=[]
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        write_memory(emu,'SPIRAM',0x10000,frame['cpu']);write_memory(emu,'SPIRAM',0x15000,frame['video'])
        write_memory(emu,'SRAM',a('spy_sparse_oam'),frame['cpu'][0x200:0x300])
        write_memory(emu,'SRAM',0x400+278,guard)
        before_spi=emu.memory('SPIRAM',0,0x20000)
        for index,(name,method,y,cell,meta) in enumerate(cases):
            stop('mux_prepare_run')
            write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([1,*frame['cpu'][:2],y]))
            write_memory(emu,'SRAM',a('cell_column'),bytes([cell,method]))
            write_memory(emu,'SRAM',a('spy_sparse_admit'),meta)
            write_memory(emu,'SRAM',a('spy_sparse_dirty_mask'),bytes([255])*4)
            write_memory(emu,'SRAM',0x400,seed)
            target={0:'spy_sparse_oam_cell_cached',1:'spy_sparse_oam_cell',3:'spy_sparse_row_admit',
                4:'spy_sparse_patch_row',5:'spy_sparse_patch_encode'}[method]
            stop(target)
            emu.commands(f'WRITE_REG R{r} {(r*37+index*53)&255}' for r in (*range(2,18),28,29))
            before=emu.command('READ_REGS')
            return_pc=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            emu.command(f'RUN_TO {return_pc}');emu.wait()
            after=emu.command('READ_REGS')
            assert after['regs'][24]==2,(name,after['regs'][24])
            assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
            assert after['sp']==before['sp']+2
            assert emu.memory('SRAM',0x400,278)==seed,name
            assert emu.memory('SRAM',a('spy_sparse_admit'),12)==meta,name
            assert emu.memory('SRAM',a('spy_sparse_oam'),256)==frame['cpu'][0x200:0x300]
            assert emu.memory('SRAM',0x400+278,len(guard))==guard
            stop('mux_prepare_done')
            results.append(dict(name=name,method=method,y=y,cell=cell,metadata_hex=meta.hex(),status=2))
            if (index+1)%100==0:print(f'PASS: {index+1} selected-cell rejection cases',flush=True)
        assert emu.memory('SPIRAM',0,0x20000)==before_spi
    assert hashes=={p:h(ROOT/p) for p in hashes} and all(h(p)==v for p,v in bindings.items())
    report=dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),cases=len(results),results=results,
        retained_workspace_preserved=True,source_oam_preserved=True,spi_preserved=True,
        native_selected_cell_guards_implemented=True,incremental_field_publication_implemented=False,gameplay_integrated=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(results)} selected-cell/admission/patch rejection cases')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference',default=str(ROOT/'data/reference'))
    main(p.parse_args())
