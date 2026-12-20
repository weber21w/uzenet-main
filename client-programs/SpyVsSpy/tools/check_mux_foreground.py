#!/usr/bin/env python3
"""Check native FG-only snapshots and independently recomposed BG second passes.

Only original CPU/PPU/ROM inputs are supplied. Native OAM loading, foreground
publication and every background row run without host row inputs. The second
pass deliberately poisons OAM, verifying it has no sprite dependency. No native
cache-credit planner, active preparation deadline or complete game fit is claimed.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from check_sparse import scenes
from direct_frame_format import HEADER,OFFSETS,PALETTES,MASKS,FOREGROUND,to_sparse
from mainloop_oracle import WorkEmulator
from mux_foreground_format import BASE,CAPACITY,FG_PIXELS,from_direct,to_sparse_rows
from rom import ROOT,Rom,source_rom,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    parent_path = ROOT/'data/tests/direct-frame/report.json'
    parent_hash = h(parent_path)
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and all(h(ROOT/p) == v for p,v in parent['sources'].items())
    plan_path = ROOT/'data/tests/mux-plan/report.json'
    plan_hash = h(plan_path)
    plans = json.loads(plan_path.read_text())
    assert plans['passed'] and all(h(ROOT/p) == v for p,v in plans['sources'].items())
    rom = Rom.read(source_rom())
    assert rom.digest == parent['rom_sha256']
    rows,captures = scenes(rom,args.reference)
    inputs = {name:(cpu,ppu) for name,cpu,ppu in rows}
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/mux_foreground.S','src/mux_background_row.S','src/sparse_oam_line.S','src/direct_split.S',
        'src/sparse_encode.S','tests/mux_foreground_fixture.S',str(kernel))
    elf,syms = build(args,'mux-foreground',sources,
        ('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths = (*sources,'src/mux_foreground.h','src/sparse_line.S','src/sparse_config.h',
        'src/resident_state.h','src/ppu_config.h','src/storage_config.h',
        'tools/check_mux_foreground.py','tools/mux_foreground_format.py','tools/check_sparse.py','tools/check_fat.py',
        'tools/mainloop_oracle.py','tools/emulator.py','tools/direct_frame_format.py','tools/sparse_format.py',
        'data/storage.inc','data/SpyVsSpy.dat','data/sparse/pair-encode.bin','data/stream/config.inc',*captures)
    hashes = {p:h(ROOT/p) for p in paths}
    a = lambda n: syms[n] & 65535
    assert a('mux_prepare_cache') == a('mux_prepare_workspace') == 0x400
    assert a('mux_prepare_lut') == 0xb00 and a('__bss_end') < 0x400
    assert BASE >= 0x15824 and BASE+CAPACITY <= 0x18000
    directory = elf.parent
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    fixtures = list(parent['results'])
    challenge = plans['original_chr_challenge']
    assert h(ROOT/challenge['source']) == challenge['sha256']
    challenge_field = (ROOT/challenge['source']).read_bytes()
    cpu = bytearray(2048)
    cpu[:2] = bytes([0xa0,20])
    tile = challenge['rom_chr_tile_indexes'][0]
    for i in range(64):
        cpu[0x200+i*4:0x204+i*4] = bytes([i//8*16,tile%256 | tile//256,i%4,1+i%8*16])
    ppu = bytearray(16384)
    ppu[0x3f00:0x3f20] = challenge_field[HEADER+16:HEADER+48]
    inputs['original-chr-oam-challenge'] = (bytes(cpu),bytes(ppu))
    fixtures.append(dict(name='original-chr-oam-challenge',native_field=challenge['source'],
        native_field_sha256=challenge['sha256']))
    if args.limit:
        fixtures = fixtures[:args.limit]
    guards = []
    for symbol,size in (('mux_hot_guard',416),('mux_audio_guard',24)):
        guards.append((a(symbol),bytes((i*37+19) & 255 for i in range(size))))
    for start,end in ((a('__bss_end'),0x400),(0x400+278,0x1000)):
        guards.append((start,bytes((i*53+7) & 255 for i in range(end-start))))
    results = []
    pixels = 0
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        def unchanged(before,allowed):
            after = emu.memory('SPIRAM',0,0x20000)
            for start,end in zip((0,*[b for _,b in allowed]),(*[a for a,_ in allowed],0x20000)):
                assert after[start:end] == before[start:end], (hex(start),hex(end),'SPI ownership')
        def check_guards():
            for address,data in guards:
                assert emu.memory('SRAM',address,len(data)) == data, (hex(address),'Preserved allocation')
        def seed_command(kind,cpu,y=0):
            stop('mux_prepare_run')
            write_memory(emu,'SRAM',a('mux_prepare_workspace'),bytes([0x67])*278)
            write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([kind,cpu[0],cpu[1],y]))
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        for address,data in guards:
            write_memory(emu,'SRAM',address,data)
        for frame in fixtures:
            gold = (ROOT/frame['native_field']).read_bytes()
            assert h(ROOT/frame['native_field']) == frame['native_field_sha256']
            expected = from_direct(gold)
            cpu,ppu = inputs[frame['name']]
            write_memory(emu,'SPIRAM',0x10000,cpu)
            video = ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0])
            write_memory(emu,'SPIRAM',0x15000,video)
            times = []
            for replay in range(2):
                write_memory(emu,'SPIRAM',BASE,bytes([0x97])*CAPACITY)
                external = emu.memory('SPIRAM',0,0x20000)
                seed_command(0,cpu)
                write_memory(emu,'SRAM',a('spy_sparse_oam'),bytes([0xd7])*256)
                stop('spy_mux_foreground')
                emu.commands(f'WRITE_REG R{r} {(r*37+replay*53) & 255}' for r in (*range(2,18),28,29))
                before = emu.command('READ_REGS')
                stack = emu.memory('SRAM',(before['sp']+1) & 4095,2)
                return_pc = int.from_bytes(stack,'big')
                if not replay:
                    stop('spy_sparse_oam_line')
                    assert emu.memory('SRAM',a('spy_sparse_oam'),256) == cpu[0x200:0x300]
                    assert emu.memory('SPIRAM',BASE,1) == b'\0'
                    stop('spy_mux_foreground_publish')
                    pending = emu.memory('SPIRAM',BASE,len(expected))
                    assert pending[:4] == bytes(4) and pending[4:] == expected[4:]
                emu.command(f'RUN_TO {return_pc}');emu.wait()
                after = emu.command('READ_REGS')
                assert after['regs'][24] == 0 and after['regs'][22] | after['regs'][23] << 8 == len(expected)
                assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
                assert after['sp'] == before['sp']+2
                times.append(after['cycle']-before['cycle'])
                stop('mux_prepare_done')
                actual = emu.memory('SPIRAM',BASE,len(expected))
                assert actual == expected, (frame['name'],'Native compact snapshot')
                assert emu.memory('SRAM',a('spy_sparse_oam'),256) == cpu[0x200:0x300]
                check_guards()
                unchanged(external,[(BASE,BASE+len(expected))])
            assert times[0] == times[1]
            output = directory/'fields'/(frame['name']+'.mfgs')
            write_if_changed(output,actual)
            # OAM is deliberately unrelated in the second pass. Composed FG
            # bytes already retain the BG visible through transparent pixels.
            oam_poison = bytes((i*17+0xf1) & 255 for i in range(256))
            write_memory(emu,'SRAM',a('spy_sparse_oam'),oam_poison)
            write_memory(emu,'SPIRAM',0x18000,bytes([0xb7])*15360)
            external = emu.memory('SPIRAM',0,0x20000)
            seed_command(2,cpu)
            before_bg = emu.command('READ_REGS')['cycle']
            stop('spy_mux_background_row')
            bg_before = emu.command('READ_REGS')
            return_pc = int.from_bytes(emu.memory('SRAM',(bg_before['sp']+1) & 4095,2),'big')
            emu.command(f'RUN_TO {return_pc}');emu.wait()
            bg_after = emu.command('READ_REGS')
            assert bg_after['regs'][24] == 0 and bg_after['sp'] == bg_before['sp']+2
            assert all(bg_before['regs'][r] == bg_after['regs'][r] for r in (*range(1,18),28,29))
            stop('mux_prepare_done')
            bg_cycles = emu.command('READ_REGS')['cycle']-before_bg
            assert emu.memory('SRAM',a('mux_prepare_status'),3) == b'\0\0\x3c'
            background = emu.memory('SPIRAM',0x18000,15360)
            assert emu.memory('SRAM',a('spy_sparse_oam'),256) == oam_poison
            check_guards()
            unchanged(external,[(0x18000,0x18000+15360)])
            source = to_sparse(gold)
            starts = struct.unpack_from('<241H',source,64)
            rebuilt = to_sparse_rows(actual,background)
            for y,packet in enumerate(rebuilt):
                assert packet == source[606+starts[y]:606+starts[y+1]], (frame['name'],y,'Lossless two-pass composition')
                pixels += 256
            bg_path = directory/'fields'/(frame['name']+'.bg')
            write_if_changed(bg_path,background)
            results.append(dict(name=frame['name'],source=frame['native_field'],source_sha256=h(ROOT/frame['native_field']),
                snapshot=str(output.relative_to(ROOT)),snapshot_sha256=h(output),snapshot_bytes=len(expected),
                second_pass_background=str(bg_path.relative_to(ROOT)),second_pass_background_sha256=h(bg_path),
                foreground_prepare_cycles=times[0],background_capture_cycles=bg_cycles,
                foreground_bytes=len(expected)-FG_PIXELS,rows=240,
                reconstructed_sparse_sha256=sha256(b''.join(rebuilt)).hexdigest()))
            print(f"PASS: native compact FG and independent BG second pass, {frame['name']}, {times[0]} FG clocks",flush=True)
        # All invalid scanlines reject without touching the scratch or OAM.
        rejected = []
        for y in range(240,256):
            seed_command(1,cpu,y)
            before = emu.memory('SRAM',a('mux_prepare_workspace'),278)
            external = emu.memory('SPIRAM',0,0x20000)
            stop('spy_mux_background_row')
            emu.commands(f'WRITE_REG R{r} {(r*37+y) & 255}' for r in (*range(2,18),28,29))
            before_regs = emu.command('READ_REGS')
            stop('mux_prepare_done')
            after = emu.command('READ_REGS')
            assert emu.memory('SRAM',a('mux_prepare_status'),1) == b'\2'
            assert emu.memory('SRAM',a('mux_prepare_workspace'),278) == before
            assert all(before_regs['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
            unchanged(external,[])
            check_guards()
            rejected.append(y)
    assert hashes == {p:h(ROOT/p) for p in hashes} and h(parent_path) == parent_hash and h(plan_path) == plan_hash
    report = dict(passed=True,scope=__doc__,sources=hashes,native_field_report_sha256=parent_hash,
        original_chr_challenge_report_sha256=plan_hash,rom_sha256=rom.digest,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),fields=len(results),native_fg_calls=2*len(results),
        native_bg_rows=len(results)*240,identity_pixel_checks=pixels,results=results,rejected_background_rows=rejected,
        foreground_base=BASE,maximum_snapshot_bytes=CAPACITY,maximum_snapshot_end=BASE+CAPACITY,
        workspace_bytes=278,workspace_aliases_blanked_cache=True,internal_source_oam_bytes=256,full_source_ram_bytes=0,
        independent_hot_state_bytes=416,independent_audio_bytes=24,cache_bytes=1536,cache_guard_bytes=35,lookup_bytes=1025,
        fixture_bss_end=a('__bss_end'),fixture_storage_end=a('mux_prepare_storage_end'),
        fixture_stack_headroom=0x1100-a('_end'),
        source_state_preserved=True,publication_magic_written_last=True,second_pass_oam_independent=True,
        native_cache_planner_implemented=False,incremental_preparation_implemented=False,
        production_deadline_qualified=False,full_game_fit_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--limit',type=int)
    main(p.parse_args())
