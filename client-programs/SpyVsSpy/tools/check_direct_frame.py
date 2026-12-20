#!/usr/bin/env python3
"""Verify native direct BG/FG field preparation from live original inputs.

The field retains every original identity and palette without host-installed
planes. It does not implement a resident FG cache, active scanout or deadlines.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build,write_memory
from check_sparse import scenes
from direct_frame_format import BASE,CAPACITY,HEADER,from_sparse,to_sparse,tile_inventory
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    root = ROOT/'data/tests/direct-frame'
    root.mkdir(parents=True,exist_ok=True)
    parent_path = ROOT/'data/tests/sparse-frame/report.json'
    parent_hash = h(parent_path)
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and all(h(ROOT/p) == v for p,v in parent['sources'].items())
    rom = Rom.read(source_rom())
    assert parent['rom_sha256'] == rom.digest
    originals = {r['name']:r for r in parent['results']}
    rows,captures = scenes(rom,args.reference)
    assert set(originals) == {r[0] for r in rows}
    if args.limit:
        rows = rows[:args.limit]
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/direct_frame.S','src/direct_split.S','src/sparse_line.S','src/sparse_encode.S',
        'src/sparse_palette.S','tests/direct_frame_fixture.S',str(kernel))
    elf,symbols = build(args,'direct-frame',sources,('-Wl,-Tdata=0x800900',))
    paths = (*sources,'src/direct_frame.h','src/sparse_config.h','src/ppu_config.h','src/storage_config.h',
        'src/resident_state.h','tests/sparse_fixture.S','tools/check_direct_frame.py','tools/direct_frame_format.py',
        'tools/check_sparse.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py',
        'tools/sparse_format.py','data/sparse/pair-encode.bin','data/stream/config.inc',
        'data/storage.inc','data/SpyVsSpy.dat','data/stream/nes-dac.bin')
    hashes = {p:h(ROOT/p) for p in paths}
    hashes.update(captures)
    a = lambda n: symbols[n] & 65535
    run = root/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    results = []
    payload = (ROOT/'data/SpyVsSpy.dat').read_bytes()
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {symbols[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2
        stop('sparse_ready')
        write_memory(emu,'SPIRAM',0,payload)
        guard = bytes((i*73+19) & 255 for i in range(16))
        lut = bytes((i*53+7) & 255 for i in range(1025))
        write_memory(emu,'SRAM',a('sparse_lut_guard'),lut)
        write_memory(emu,'SRAM',a('sparse_guard'),guard)
        tail_base = a('__bss_end')
        tail_guard = bytes((i*37+9) & 255 for i in range(0x1000-tail_base))
        write_memory(emu,'SRAM',tail_base,tail_guard)
        write_memory(emu,'SPIRAM',BASE,bytes([0x97])*CAPACITY)
        for name,cpu,ppu in rows:
            original_path = ROOT/originals[name]['native_field_archive']
            assert h(original_path) == originals[name]['frame_sha256']
            raw = original_path.read_bytes()
            gold = from_sparse(raw)
            assert to_sparse(gold) == raw
            write_memory(emu,'SRAM',0x100,cpu)
            video = ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0])
            write_memory(emu,'SPIRAM',0x15000,video)
            before_external = emu.memory('SPIRAM',0,0x20000)
            cycles = []
            for replay in range(2):
                stop('sparse_run')
                write_memory(emu,'SRAM',a('sparse_workspace'),bytes([0x67])*278)
                write_memory(emu,'SRAM',a('sparse_kind'),bytes([0,cpu[0],cpu[1],0]))
                stop('spy_direct_frame')
                before = emu.command('READ_REGS')
                stack = emu.memory('SRAM',(before['sp']+1) & 4095,2)
                return_pc = int.from_bytes(stack,'big')
                if not replay:
                    stop('spy_sparse_line')
                    assert emu.memory('SPIRAM',BASE+HEADER,1) == b'\0'
                    stop('spy_direct_frame_publish')
                    pending = emu.memory('SPIRAM',BASE,len(gold))
                    assert pending[:HEADER] == gold[:HEADER]
                    assert pending[HEADER:HEADER+4] == bytes(4)
                    assert pending[HEADER+4:] == gold[HEADER+4:]
                emu.command(f'RUN_TO {return_pc}');emu.wait()
                after = emu.command('READ_REGS')
                assert after['regs'][24] == 0
                assert after['regs'][22] | after['regs'][23] << 8 == len(gold)
                assert all(before['regs'][r] == after['regs'][r] for r in (*range(2,18),28,29))
                assert after['regs'][1] == 0
                assert after['sp'] == before['sp']+2  # RET consumes the caller PC.
                cycles.append(after['cycle']-before['cycle'])
                stop('sparse_done')
                actual = emu.memory('SPIRAM',BASE,len(gold))
                assert actual == gold, (name,'Field bytes',[(i,x,y) for i,(x,y) in enumerate(zip(actual,gold)) if x != y][:12])
                assert to_sparse(actual) == raw
                external = emu.memory('SPIRAM',0,0x20000)
                assert external[:BASE] == before_external[:BASE]
                assert external[BASE+len(gold):] == before_external[BASE+len(gold):]
                assert emu.memory('SRAM',0x100,2048) == cpu
                assert emu.memory('SRAM',a('sparse_lut_guard'),1025) == lut
                assert emu.memory('SRAM',a('sparse_guard'),16) == guard
                assert emu.memory('SRAM',tail_base,len(tail_guard)) == tail_guard
            assert cycles[0] == cycles[1], (name,'Replay cycles')
            path = root/'fields'/(name+'.bin')
            path.parent.mkdir(exist_ok=True)
            write_if_changed(path,actual)
            results.append(dict(name=name,source=str(original_path.relative_to(ROOT)),source_sha256=h(original_path),
                native_field=str(path.relative_to(ROOT)),native_field_sha256=h(path),field_bytes=len(actual),
                native_function_cycles=cycles[0],**tile_inventory(raw)))
            print(f'PASS: native direct field {name}, {len(actual)} bytes, {cycles[0]} clocks',flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes}
    assert h(parent_path) == parent_hash
    report = dict(passed=True,scope=__doc__,rom_sha256=rom.digest,sources=hashes,
        original_native_report_sha256=h(parent_path),fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        frames=len(results),native_calls=len(results)*2,rows=len(results)*240,results=results,
        frame_base=BASE,frame_capacity=CAPACITY,workspace_bytes=278,source_ram_bytes=2048,
        lossless_original_field_roundtrip=True,native_background_field_preparation_implemented=True,
        native_foreground_field_storage_implemented=True,full_field_foreground_cache_implemented=False,
        raster_integrated=False,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(root/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--limit',type=int)
    main(p.parse_args())
