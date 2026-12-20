#!/usr/bin/env python3
"""Execute the RGB primitives on the largest observed original CPU-OAM scene.

Row calls are timed; background cost models the separately measured fixed-cost
expander, assuming compatible packed backgrounds. The peak BG is host decoded.
Geometry, CHR fetch,
flips, original-BG row preparation, allocation, SPI, game logic and raster are
excluded. This is an uncached compositor cost floor, not a complete renderer.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess

from check_fat import build, write_memory
from emulator import Emulator
from rgb_scene_probe import prepare, replay
from rom import ROOT, Rom, source_rom, write_if_changed


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def encoded_baseline(a, cpu, ppu, expected):
    """Run the existing qualified compositor on the exact same source state."""
    path = ROOT/'data/tests/ram13/report.json'
    proof = json.loads(path.read_text())
    assert proof['passed']
    for p,h in proof['sources'].items():
        assert digest(Path(p)) == h, ('stale production component fixture', p)
    elf = path.parent/'ram13.elf'
    assert digest(elf) == proof['elf_sha256']
    sy = {p[2]:int(p[0],16) for line in subprocess.check_output(
        [a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split()) == 3}
    with Emulator(a.emulator, elf.with_suffix('.uze'), ROOT/'data/tests/rgb-peak/encoded-emulator') as emu:
        def stop(name, alternate=None):
            emu.command(f'RUN_TO {sy[name]//2}'); emu.wait()
            result = emu.command('READ_REGS')
            assert result['pc'] & 32767 in {sy[n]//2 for n in (name,alternate) if n}
            return result
        addr = lambda name: sy[name] & 65535
        stop('m13_test_ready')
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        video = ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes((cpu[1],0,0,0))
        write_memory(emu,'SPIRAM',0x15000,video)
        write_memory(emu,'SPIRAM',0x10200,cpu[0x200:0x300])
        write_memory(emu,'SRAM',addr('m13_test_control'),cpu[:2])
        write_memory(emu,'SRAM',addr('spy_m13_bg_dirty'),b'\1')
        emu.command(f"BREAK SET {sy['m13_test_built']//2}")
        before = stop('spy_r13_blit_begin', 'm13_test_built')
        reached_blit = before['pc'] & 32767 == sy['spy_r13_blit_begin']//2
        after = None
        if reached_blit:
            after = stop('spy_r13_blit_done')
            stop('m13_test_built')
        status = emu.memory('SRAM',addr('m13_test_status'),1)[0]
        prefix = emu.memory('SRAM',addr('spy_m13_bg_count'),1)[0]
        count = emu.memory('SRAM',addr('spy_r13_restore_count'),1)[0]
        if not status:
            native = emu.memory('SRAM',0x100,3228)
            restore = emu.memory('SRAM',addr('spy_r13_restore'),count*3)
            from ram13_pixels import decode
            actual = decode(native,restore,prefix,addr('vram'),
                            emu.memory('SRAM',addr('spy_r13_band_live'),2))[:224*192]
            assert actual == expected, 'same-state encoded baseline pixels'
        rom_hud = emu.memory('SRAM',addr('spy_r13_keep_hud'),1)[0]
    return dict(component_report_sha256=digest(path), fixture_elf_sha256=digest(elf),
                status=status, background_ram_tiles=prefix, sprite_ram_tiles=count-rom_hud,rom_hud_tiles=rom_hud,
                reached_sprite_blit=reached_blit,
                blit_wall_clocks=after['cycle']-before['cycle'] if after else None,
                pixels_matched=not status, full_speed_qualified=False)


def main(a):
    primitive_path = ROOT/'data/tests/rgb-blit/report.json'
    primitives = json.loads(primitive_path.read_text())
    assert primitives['passed'] and primitives['row_cases'] == 20480
    for p,h in primitives['sources'].items():
        assert digest(ROOT/p) == h, ('stale RGB primitive proof', p)
    assert digest(Path(a.emulator)) == primitives['emulator_sha256']
    peak_path = ROOT/'data/rgb/peak/report.json'
    peak = json.loads(peak_path.read_text())
    assert peak['passed'] and peak['cpu_matches_full_trace']
    for p,h in peak['sources'].items():
        assert digest(Path(p)) == h, ('stale original peak proof', p)
    for p,h in peak['outputs'].items():
        assert digest(peak_path.parent/p) == h
    rom = Rom.read(source_rom())
    assert rom.digest == peak['rom_sha256'] == primitives['rom_sha256']
    probes, bindings = prepare(rom, peak_path.parent)
    probes = [p for p in probes if p['name'] == 'captured-peak']
    assert len(probes) == 1
    demand = json.loads((ROOT/'data/analysis/rgb-tile-demand/report.json').read_text())
    assert probes[0]['touched_tiles'] == demand['peak']['sprite_tiles'] == 57
    elf, sy = build(a, 'rgb-peak', ('src/rgb_blit.S','tests/rgb_blit_fixture.S'), ('-Wl,-Tdata=0x800e00',))
    with Emulator(a.emulator, elf.with_suffix('.uze'), elf.parent/'emulator') as emu:
        def stop(name):
            emu.command(f'RUN_TO {sy[name]//2}')
            emu.wait()
            state = emu.command('READ_REGS')
            assert state['pc'] & 32767 == sy[name]//2
            return state
        stop('rgb_ready')
        results = replay(emu, sy, stop, probes, max(primitives['background_copy_call_clocks']))
    baseline = encoded_baseline(a, (peak_path.parent/'peak.cpu').read_bytes(),
                                (peak_path.parent/'peak.ppu').read_bytes(), probes[0]['expected'])
    report = dict(passed=True, scope=__doc__, rom_sha256=rom.digest,
        movie_frame=peak['movie_frame'], cpu_matches_full_trace=True,
        sources={str(Path(__file__).relative_to(ROOT)): digest(Path(__file__)),
                 'tools/ram13_pixels.py': digest(ROOT/'tools/ram13_pixels.py'),
                 str(primitive_path.relative_to(ROOT)): digest(primitive_path),
                 str(peak_path.relative_to(ROOT)): digest(peak_path)},
        scene_inputs=bindings, fixture_elf_sha256=digest(elf),
        emulator_sha256=digest(Path(a.emulator)), results=results,
        background_expansion_cost_is_modeled=True, source_background_decoded_on_host=True,
        compatible_production_background_format_for_peak_implemented=baseline['pixels_matched'],
        cache_hits_used=False, full_frame_qualified=False, physical_raster_qualified=False,
        native_gameplay_tas_qualified=False, production_runtime_changed=False)
    report['same_state_encoded_baseline'] = baseline
    write_if_changed(elf.parent/'report.json', json.dumps(report, indent=2)+'\n')
    print(f"PASS peak source scene: movie frame {peak['movie_frame']}, 57 touched cells, exact RGB pixels", flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator', required=True)
    parser.add_argument('--packrom', required=True)
    parser.add_argument('--avr-prefix', default='avr-')
    main(parser.parse_args())
