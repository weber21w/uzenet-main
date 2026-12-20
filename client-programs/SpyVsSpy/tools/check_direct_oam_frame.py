#!/usr/bin/env python3
"""Verify native field preparation without a full resident source-RAM image.

Original OAM is loaded natively from canonical SPI state into a 256-byte window.
Separate hot-state, two FG banks, metadata, palette/audio and LUT regions are
preserved. This is not a full-game link, an active refill or a deadline claim.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build,write_memory
from check_sparse import scenes
from direct_frame_format import BASE,CAPACITY,HEADER,to_sparse
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    parent_path = ROOT/'data/tests/direct-frame/report.json'
    parent_hash = h(parent_path)
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and all(h(ROOT/p) == v for p,v in parent['sources'].items())
    rom = Rom.read(source_rom())
    assert rom.digest == parent['rom_sha256']
    rows,captures = scenes(rom,args.reference)
    inputs = {name:(cpu,ppu) for name,cpu,ppu in rows}
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/direct_oam_frame.S','src/sparse_oam_line.S','src/direct_split.S','src/sparse_encode.S',
        'src/sparse_palette.S','tests/direct_oam_frame_fixture.S',str(kernel))
    elf,syms = build(args,'direct-oam-frame',sources,('-Wl,-Tdata=0x800100',))
    paths = (*sources,'src/direct_frame.S','src/direct_frame.h','src/sparse_line.S','src/sparse_config.h',
        'src/resident_state.h','src/ppu_config.h','src/storage_config.h','tests/sparse_fixture.S',
        'tools/check_direct_oam_frame.py','tools/check_sparse.py','tools/check_fat.py','tools/mainloop_oracle.py',
        'tools/emulator.py','tools/direct_frame_format.py','tools/sparse_format.py','data/storage.inc',
        'data/SpyVsSpy.dat','data/sparse/pair-encode.bin','data/stream/config.inc',*captures)
    hashes = {p:h(ROOT/p) for p in paths}
    a = lambda n: syms[n] & 65535
    assert a('spy_sparse_oam') == a('oam_hot_guard')+416
    assert a('oam_cache_guard') == a('spy_sparse_oam')+256
    assert a('sparse_lut_guard') % 256 == 0
    directory = elf.parent
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    fixtures = parent['results'][:args.limit] if args.limit else parent['results']
    guards = []
    for symbol,size in (('oam_hot_guard',416),('oam_cache_guard',1024),('oam_meta_guard',96),
        ('oam_palette_guard',256),('oam_audio_guard',24),('sparse_lut_guard',1025),('sparse_guard',16)):
        guards.append((a(symbol),bytes((i*37+19) & 255 for i in range(size))))
    guards.append((a('__bss_end'),bytes((i*53+7) & 255 for i in range(0x1000-a('__bss_end')))))
    padding = a('oam_audio_guard')+24
    guards.append((padding,bytes((i*29+11) & 255 for i in range(a('sparse_lut_guard')-padding))))
    results = []
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('sparse_ready')
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        write_memory(emu,'SPIRAM',BASE,bytes([0x97])*CAPACITY)
        for address,data in guards:
            write_memory(emu,'SRAM',address,data)
        for frame in fixtures:
            gold = (ROOT/frame['native_field']).read_bytes()
            assert h(ROOT/frame['native_field']) == frame['native_field_sha256']
            cpu,ppu = inputs[frame['name']]
            write_memory(emu,'SPIRAM',0x10000,cpu)
            video = ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0])
            write_memory(emu,'SPIRAM',0x15000,video)
            external = emu.memory('SPIRAM',0,0x20000)
            times = []
            for replay in range(2):
                stop('sparse_run')
                write_memory(emu,'SRAM',a('spy_sparse_oam'),bytes([0xd7])*256)
                write_memory(emu,'SRAM',a('sparse_workspace'),bytes([0x67])*278)
                write_memory(emu,'SRAM',a('sparse_kind'),bytes([0,cpu[0],cpu[1],0]))
                stop('spy_direct_oam_frame')
                emu.commands(f'WRITE_REG R{r} {(r*37+replay*53) & 255}' for r in (*range(2,18),28,29))
                before = emu.command('READ_REGS')
                stack = emu.memory('SRAM',(before['sp']+1) & 4095,2)
                return_pc = int.from_bytes(stack,'big')
                if not replay:
                    stop('spy_sparse_oam_line')
                    assert emu.memory('SRAM',a('spy_sparse_oam'),256) == cpu[0x200:0x300]
                    assert emu.memory('SPIRAM',BASE+HEADER,1) == b'\0'
                    stop('spy_direct_oam_publish')
                    pending = emu.memory('SPIRAM',BASE,len(gold))
                    assert pending[:HEADER] == gold[:HEADER]
                    assert pending[HEADER:HEADER+4] == bytes(4) and pending[HEADER+4:] == gold[HEADER+4:]
                emu.command(f'RUN_TO {return_pc}');emu.wait()
                after = emu.command('READ_REGS')
                assert after['regs'][24] == 0 and after['regs'][22] | after['regs'][23] << 8 == len(gold)
                assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
                assert after['sp'] == before['sp']+2
                times.append(after['cycle']-before['cycle'])
                stop('sparse_done')
                assert emu.memory('SPIRAM',BASE,len(gold)) == gold
                assert emu.memory('SRAM',a('spy_sparse_oam'),256) == cpu[0x200:0x300]
                for address,data in guards:
                    assert emu.memory('SRAM',address,len(data)) == data, (frame['name'],hex(address),'Preserved allocation')
                actual = emu.memory('SPIRAM',0,0x20000)
                assert actual[:BASE] == external[:BASE]
                assert actual[BASE+len(gold):] == external[BASE+len(gold):]
            assert times[0] == times[1]
            assert sha256(to_sparse(gold)).hexdigest() == frame['source_sha256']
            results.append(dict(name=frame['name'],field_sha256=frame['native_field_sha256'],
                native_function_cycles=times[0],full_resident_cycles=frame['native_function_cycles']))
            print(f"PASS: native OAM-window field {frame['name']}, {times[0]} clocks",flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and h(parent_path) == parent_hash
    report = dict(passed=True,scope=__doc__,sources=hashes,native_field_report_sha256=parent_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),fields=len(results),native_calls=len(results)*2,
        results=results,internal_source_oam_bytes=256,full_resident_source_ram_bytes=0,
        separate_hot_state_bytes=416,separate_foreground_bank_bytes=1024,separate_metadata_bytes=96,
        separate_palette_selector_bytes=256,separate_inline_audio_bytes=24,lookup_bytes=1025,workspace_bytes=278,
        fixture_bss_end=a('__bss_end'),fixture_stack_headroom=0x1100-a('__bss_end'),
        source_oam_loaded_natively=True,canonical_spi_state_preserved=True,other_sram_allocations_preserved=True,
        full_game_fit_qualified=False,active_refill_implemented=False,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--limit',type=int)
    main(p.parse_args())
