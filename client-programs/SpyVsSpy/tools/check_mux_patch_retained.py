#!/usr/bin/env python3
"""Verify native plan reuse, BG/metadata patches and exact full-plan fallback.

Only original CPU/PPU/ROM inputs are supplied. Native retained updates create
dirty masks; native preflight decides whether cache reuse is exact. Every final
plan matches an independent complete plan of the changed original pixels.
This does not establish live publication, game timing or complete game fit.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from audit_mux_plan import package
from check_fat import build, write_memory
from check_sparse_frame import expected_frame
from direct_frame_format import from_sparse, MASKS, FOREGROUND
from mainloop_oracle import WorkEmulator
from mux_foreground_format import BASE, CAPACITY, FG_OFFSETS, from_direct
from mux_native_inputs import corpus
from mux_shared_format import plan
from rom import ROOT, Rom, source_rom, chr_pixels, write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    frames, bindings, rom_hash = corpus(args.reference)
    if args.limit:
        frames = frames[:args.limit]
    tiles = chr_pixels(Rom.read(source_rom()).chr)
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/mux_patch_retained.S', 'src/mux_retained_field.S', 'src/sparse_retained_packet.S',
               'src/mux_dictionary.S', 'src/mux_stream_init.S', 'src/mux_stream_row.S', 'src/mux_interleave.S',
               'src/sparse_retained.S', 'src/sparse_decode.S', 'src/sparse_dirty_field.S', 'src/sparse_patch_row.S',
               'src/sparse_oam_cell.S', 'src/sparse_row_admit.S', 'src/sparse_oam_line.S', 'src/sparse_encode.S',
               'src/direct_split.S', 'tests/mux_patch_retained_fixture.S', str(kernel))
    elf, syms = build(args, 'mux-patch-retained', sources, ('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    directory = elf.parent
    info = directory/'fixture.properties'
    write_if_changed(info, 'name=Spy retained plan patch test\nauthor=Uzebox port project\nyear=2026\nspiram=4\n'
                     +'dependency='+str(ROOT/'data/SpyVsSpy.dat')+'\n')
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix('.hex')), str(elf.with_suffix('.uze')), str(info)],
                   cwd=ROOT/'default', check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    paths = (*sources, 'src/mux_foreground.S', 'src/mux_native_field.S', 'src/mux_complete_field.S',
             'src/mux_foreground.h', 'src/mux_plan.h', 'src/mux_stream_plan.h', 'src/sparse_retained.h',
             'src/sparse_dirty_field.h', 'src/sparse_dirty.h', 'src/sparse_admit.h', 'src/sparse_config.h',
             'src/sparse_line.S', 'src/resident_state.h', 'src/ppu_config.h', 'src/storage_config.h',
             'tests/mux_retained_plan_fixture.S', 'tests/mux_foreground_fixture.S', 'tools/check_mux_patch_retained.py',
             'tools/check_fat.py', 'tools/mainloop_oracle.py', 'tools/emulator.py', 'tools/rom.py',
             'tools/mux_native_inputs.py', 'tools/mux_shared_format.py', 'tools/mux_format.py', 'tools/audit_mux_plan.py',
             'tools/check_sparse_frame.py', 'tools/check_sparse.py', 'tools/direct_frame_format.py',
             'tools/sparse_format.py', 'tools/mux_foreground_format.py', 'data/SpyVsSpy.dat', 'data/storage.inc',
             'data/stream/config.inc', 'data/sparse/pair-encode.bin', 'data/sparse/pair-vertices.bin')
    hashes = {p: h(ROOT/p) for p in paths}
    run = directory/'run'
    run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():
        (run/'coderom.bin').symlink_to('/dev/null')
    a = lambda n: syms[n] & 65535
    guards = [(a('mux_hot_guard'), bytes((i*37+19)&255 for i in range(416))),
              (a('mux_audio_guard'), bytes((i*43+7)&255 for i in range(24))),
              (a('__bss_end'), bytes((i*17+39)&255 for i in range(0x400-a('__bss_end')))),
              (0x400+278, bytes((i*53+17)&255 for i in range(0x1000-0x400-278)))]
    def field(cpu, video):
        ppu = bytearray(16384)
        ppu[0x2000:0x2800], ppu[0x3f00:0x3f20] = video[:2048], video[2048:2080]
        return from_sparse(expected_frame(tiles, cpu, ppu))
    def gold(data):
        chosen = plan(data)
        assert chosen['admitted']
        out = bytearray(package(data, chosen))
        out[4], out[54] = 2, int(chosen['refill_bytes'] != 0)
        return bytes(out)
    results, rejects, errors = [], [], []
    with WorkEmulator(args.emulator, elf.with_suffix('.uze'), run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff == syms[label]//2
        def source(cpu, video):
            write_memory(emu, 'SPIRAM', 0x10000, cpu)
            write_memory(emu, 'SPIRAM', 0x15000, video)
            write_memory(emu, 'SRAM', a('spy_sparse_oam'), cpu[0x200:0x300])
        def invoke(kind, cpu, method=0):
            stop('mux_prepare_run')
            write_memory(emu, 'SRAM', a('mux_prepare_kind'), bytes([kind, *cpu[:2], 0]))
            write_memory(emu, 'SRAM', a('mux_retained_method'), bytes([method]))
            name = {1:'spy_mux_retained_field', 2:'spy_mux_try_patch_retained', 3:'spy_mux_update_retained_field'}.get(method,
                'spy_sparse_retained_init' if kind == 0 else 'spy_sparse_retained_update')
            stop(name)
            emu.commands(f'WRITE_REG R{r} {(r*37+method*13)&255}' for r in (*range(2,18),28,29))
            before = emu.command('READ_REGS')
            ret = int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            emu.command(f'RUN_TO {ret}')
            emu.wait()
            after = emu.command('READ_REGS')
            assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
            assert after['sp'] == before['sp']+2
            stop('mux_prepare_done')
            for address, data in guards:
                assert emu.memory('SRAM',address,len(data)) == data, hex(address)
            return after['regs'], after['cycle']-before['cycle']
        stop('mux_prepare_ready')
        write_memory(emu, 'SPIRAM', 0, bytes((i*53+19)&255 for i in range(0x40000)))
        write_memory(emu, 'SPIRAM', 0, (ROOT/'data/SpyVsSpy.dat').read_bytes())
        for address, data in guards:
            write_memory(emu, 'SRAM', address, data)
        for base in frames:
            cpu, video, original = bytearray(base['cpu']), bytearray(base['video']), base['field']
            source(cpu, video)
            assert invoke(0,cpu)[0][24] == 0
            assert invoke(1,cpu,1)[0][24] == 0
            old_plan = emu.memory('SPIRAM',0x18000,23775)
            assert old_plan == gold(original)
            # Find a complete tile outside FG cells, so a tile-only edit has
            # unchanged cached foreground even in the streaming test scenes.
            masks = [int.from_bytes(original[MASKS+y*4:MASKS+y*4+4],'little') for y in range(240)]
            tile_row, cell = next((r,c) for r in range(30) for c in range(32) if not any(masks[r*8+j]>>c&1 for j in range(8)))
            for step in ('noop', 'palette', 'background-tile', 'attribute', 'sprite-visibility', 'noop-after-visibility'):
                if step == 'palette':
                    video[2049] ^= 1
                elif step == 'background-tile':
                    video[(cpu[0]&1)*1024+tile_row*32+cell] ^= 1
                elif step == 'attribute':
                    video[(cpu[0]&1)*1024+960+tile_row//4*8+cell//4] ^= 255
                elif step == 'sprite-visibility':
                    cpu[1] ^= 16
                current = field(cpu, video)
                fg_same = original[MASKS:] == current[MASKS:]
                source(cpu, video)
                assert invoke(1,cpu)[0][24] == 0
                before = bytearray(emu.memory('SPIRAM',0,0x40000))
                if not fg_same:
                    regs, clocks = invoke(1,cpu,2)
                    assert regs[24] == 2 and emu.memory('SPIRAM',0,0x40000) == before
                    rejects.append(dict(name=base['name'],step=step,cycles=clocks))
                regs, clocks = invoke(1,cpu,3)
                assert regs[24] == 0 and regs[22] | regs[23]<<8 == 23775, (base['name'],step,'status',regs[24])
                actual = emu.memory('SPIRAM',0x18000,23775)
                expected = gold(current)
                assert actual == expected, (base['name'],step,'patched plan differs',next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),None))
                snapshot = from_direct(current)
                assert emu.memory('SPIRAM',BASE,len(snapshot)) == snapshot
                external = emu.memory('SPIRAM',0,0x40000)
                if fg_same:
                    assert regs[20] != 3 and actual[124:1695] == old_plan[124:1695]
                    for y in range(240):
                        at = 1695+y*92
                        assert actual[at:at+8] == old_plan[at:at+8]
                    if step.startswith('noop'):
                        assert regs[20:22] == [0,0] and external == before
                    for start,end in ((BASE,BASE+len(snapshot)),(0x18000,0x18000+23775)):
                        before[start:end] = external[start:end]
                else:
                    assert regs[20:22] == [3,240]
                    for start,end in ((BASE,BASE+len(snapshot)),(0x18000,0x18000+23775),(0x1dd00,0x1e623)):
                        before[start:end] = external[start:end]
                assert external == before, (base['name'],step,'SPI outside allowed plan arenas')
                archive = directory/'plans'/(base['name']+'--'+step+'.mux')
                write_if_changed(archive, actual)
                results.append(dict(name=base['name'],step=step,mode=regs[20],patched_rows=regs[21],cycles=clocks,
                                    foreground_unchanged=fg_same,plan_file=str(archive.relative_to(ROOT)),plan_sha256=h(archive)))
                old_plan, original = actual, current
                print(f"PASS: plan update {base['name']} {step}: mode{regs[20]}, {clocks} clocks",flush=True)
        # Leave a valid pending BG update, then inject independent faults.
        # Every malformed preflight must preserve the old complete plan and
        # every SPI byte, including when selector validation fails in a band
        # outside the changed rows.
        video[(cpu[0]&1)*1024] ^= 1
        source(cpu,video)
        assert invoke(1,cpu)[0][24] == 0
        stable = emu.memory('SPIRAM',0,0x40000)
        faults = ((0x18000,b'\0'),(0x18004,b'\1'),(0x18008,b'\xef'),
                  (BASE+4,b'\2'),(BASE+5,bytes([cpu[0]^1])),(0x20000,b'\0'),
                  (0x20005,bytes([cpu[0]^1])),(BASE+FG_OFFSETS,b'\xff\xff'),
                  (0x20020+100,b'\4'),(0x20020+117,b'\x43'),
                  (0x20020,b'\xff'*4),(0x20020+16*128+100,b'\4'))
        for address,value in faults:
            write_memory(emu,'SPIRAM',address,value)
            expected = bytearray(stable)
            expected[address:address+len(value)] = value
            regs,clocks = invoke(1,cpu,2)
            assert regs[24] == 1 and emu.memory('SPIRAM',0,0x40000) == expected, ('malformed preflight',hex(address))
            errors.append(dict(address=address,value=value.hex(),status=regs[24],cycles=clocks))
            write_memory(emu,'SPIRAM',address,stable[address:address+len(value)])
    assert hashes == {p:h(ROOT/p) for p in hashes} and all(h(p)==v for p,v in bindings.items())
    report = dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
                  fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),properties_sha256=h(info),
                  source_cases=len(frames),cases=len(results),results=results,foreground_rejections=rejects,errors=errors,
                  host_plans_supplied=False,host_dirty_masks_supplied=False,native_bg_plan_patching_implemented=True,
                  native_fg_plan_reallocation_incremental=False,live_update_deadline_qualified=False,
                  full_game_fit_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--limit',type=int)
    main(p.parse_args())
