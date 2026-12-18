#!/usr/bin/env python3
"""Verify native streaming initialization and row-call rejection boundaries.

Malformed native snapshots, invalid row order/range and corrupt private state
must remain unpublished and bounded. The canonical image/cache/header valid
cases are checked separately by the full native allocator and raster suites.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed

S_BASE,S_END=0x1dd00,0x1e623


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    parent_path=ROOT/'data/tests/mux-dictionary/report.json'
    parent=json.loads(parent_path.read_text())
    assert parent['passed'] and all(h(ROOT/p)==v for p,v in parent['sources'].items())
    parent_hash=h(parent_path)
    bad=[r for r in parent['results'] if r['status']==1]
    empty,=[r for r in parent['results'] if r['name']=='empty']
    assert len(bad)==19
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/mux_stream_init.S','src/mux_stream_row.S','tests/mux_stream_errors_fixture.S',str(kernel))
    elf,syms=build(args,'mux-stream-errors',sources,('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths=(*sources,'src/mux_stream_plan.h','src/mux_plan.h','src/mux_foreground.h','src/sparse_config.h',
        'src/ppu_config.h','src/storage_config.h','tests/mux_foreground_fixture.S','tools/check_mux_stream_errors.py',
        'tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py','data/SpyVsSpy.dat')
    hashes={p:h(ROOT/p) for p in paths}
    directory=elf.parent;run=directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    a=lambda n:syms[n]&65535
    guard=bytes((i*37+19)&255 for i in range(0x1000-0x400-278))
    results=[]
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        def setup(kind,y=0):
            stop('mux_prepare_run')
            write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([kind,y,0,0]))
        def finish(symbol,index):
            stop(symbol)
            emu.commands(f'WRITE_REG R{r} {(r*37+index*53)&255}' for r in (*range(2,18),28,29))
            before=emu.command('READ_REGS')
            return_pc=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            emu.command(f'RUN_TO {return_pc}');emu.wait()
            after=emu.command('READ_REGS')
            assert after['regs'][24]==1 and after['regs'][22]==after['regs'][23]==0
            assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
            assert after['sp']==before['sp']+2
            assert emu.memory('SRAM',0x400+278,len(guard))==guard
            stop('mux_prepare_done')
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,bytes((i*53+7)&255 for i in range(0x20000)))
        write_memory(emu,'SRAM',0x400+278,guard)
        for index,row in enumerate(bad):
            assert h(ROOT/row['input_file'])==row['input_sha256']
            data=(ROOT/row['input_file']).read_bytes()
            setup(0)
            write_memory(emu,'SPIRAM',0x15924,data)
            write_memory(emu,'SPIRAM',0x18000,b'MUXR')
            write_memory(emu,'SPIRAM',S_BASE,bytes([0xd7])*(S_END-S_BASE))
            before=emu.memory('SPIRAM',0,0x20000)
            finish('spy_mux_stream_init',index)
            actual=emu.memory('SPIRAM',0,0x20000)
            assert actual[:0x18000]==before[:0x18000] and actual[0x18001:S_BASE]==before[0x18001:S_BASE]
            assert actual[S_END:]==before[S_END:] and actual[0x18000]==actual[S_BASE]==0
            results.append(dict(name=row['name'],kind='snapshot',input_file=row['input_file'],input_sha256=row['input_sha256'],status=1))
        assert h(ROOT/empty['input_file'])==empty['input_sha256']
        setup(0);write_memory(emu,'SPIRAM',0x15924,(ROOT/empty['input_file']).read_bytes())
        stop('mux_prepare_done')
        assert emu.memory('SRAM',a('mux_prepare_status'),1)==b'\0'
        valid=emu.memory('SPIRAM',S_BASE,32)
        assert valid[:9]==b'MCST\1\0\xf0\0\0'
        probes=[('row-order-1',1,None),('row-order-239',239,None),('row-range-240',240,None),('row-range-255',255,None)]
        probes += [(f'state-magic-{at}',0,(at,valid[at]^1)) for at in range(5)]
        probes += [('state-next-range',0,(6,241)),('state-pending-range',0,(7,2)),
            ('state-filled-range',0,(8,65)),('state-pending-empty',0,(7,1)),('state-filled-without-pending',0,(8,1)),
            ('state-cursor-overflow-low',0,(9,1)),('state-cursor-overflow-high',0,(10,7)),('state-row-order',0,(5,1))]
        for index,(name,y,change) in enumerate(probes):
            state=bytearray(valid)
            if change is not None:state[change[0]]=change[1]
            if name=='state-cursor-overflow-low':state[10]=6
            setup(1,y);write_memory(emu,'SPIRAM',S_BASE,state)
            before=emu.memory('SPIRAM',0,0x20000)
            finish('spy_mux_stream_row',index)
            assert emu.memory('SPIRAM',0,0x20000)==before,(name,'Rejected row changes SPI')
            results.append(dict(name=name,kind='row-state',row=y,state_hex=state.hex(),status=1))
    assert hashes=={p:h(ROOT/p) for p in hashes} and h(parent_path)==parent_hash
    report=dict(passed=True,scope=__doc__,sources=hashes,original_dictionary_report_sha256=parent_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),cases=len(results),results=results,
        malformed_snapshots=19,invalid_row_calls=len(probes),rejected_rows_preserve_spi=True,
        native_streaming_allocator_implemented=True,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(results)} native streaming rejection cases')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
