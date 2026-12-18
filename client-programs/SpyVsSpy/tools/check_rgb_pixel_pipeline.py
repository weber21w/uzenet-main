#!/usr/bin/env python3
"""Replay the peak pixel pipeline using AVR-generated BG, opacity and sprites.

Geometry, source address selection, admission, allocation, CPU/SPI state movement
and physical scanout remain outside this component replay. Batches reuse scratch
RAM; this does not establish simultaneous 57-tile residency or live gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess

from check_rgb_blit import expected_row
from emulator import Emulator
from rgb_scene_probe import prepare, replay
from rom import ROOT, Rom, source_rom, write_if_changed


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def verified(path):
    report = json.loads(path.read_text())
    assert report['passed'],path
    for filename,expected in report['sources'].items():
        source = Path(filename)
        if not source.is_absolute():
            source = ROOT/source
        assert digest(source) == expected, ('stale component',path,filename)
    return report


def main(a):
    sprites_path = ROOT/'data/tests/rgb-blit/report.json'
    bg_path = ROOT/'data/tests/rgb-background/report.json'
    sprites,bg = verified(sprites_path),verified(bg_path)
    assert sprites['row_cases'] == 20480 and bg['complete_unit_corpus']
    assert digest(Path(a.emulator)) == bg['emulator_sha256'] == sprites['emulator_sha256']
    files = {
        'peak-native-bg.bin':'peak_native_bg_sha256',
        'peak-native-opacity.bin':'peak_native_opacity_sha256',
        'peak-native-sprite-requests.bin':'peak_native_sprite_requests_sha256',
        'peak-native-sprite-planes.bin':'peak_native_sprite_planes_sha256',
        'peak-native-sprite-colors.bin':'peak_native_sprite_colors_sha256',
    }
    data = {}
    for filename,key in files.items():
        path = bg_path.parent/filename
        assert digest(path) == bg[key]
        data[filename] = path.read_bytes()
    peak_path = ROOT/'data/rgb/peak/report.json'
    peak = verified(peak_path)
    assert digest(peak_path) == bg['peak_capture_report_sha256']
    for p,h in peak['outputs'].items():
        assert digest(peak_path.parent/p) == h
    rom = Rom.read(source_rom())
    assert rom.digest == sprites['rom_sha256'] == bg['rom_sha256'] == peak['rom_sha256']
    probes,bindings = prepare(rom,peak_path.parent)
    probe, = [p for p in probes if p['name'] == 'captured-peak']
    native_bg = data['peak-native-bg.bin']
    native_opacity = data['peak-native-opacity.bin']
    assert probe['background'] == native_bg
    assert len(native_bg) == len(native_opacity) == 43008
    requests = data['peak-native-sprite-requests.bin']
    planes = data['peak-native-sprite-planes.bin']
    palette = data['peak-native-sprite-colors.bin']
    assert len(requests) == len(probe['commands'])*6
    assert len(planes) == len(probe['commands'])*2 and len(palette) == 12
    cpu = (peak_path.parent/'peak.cpu').read_bytes()
    updated = []
    for index,(original,initial,patches) in enumerate(probe['commands']):
        metadata = requests[index*6:index*6+6]
        tile = int.from_bytes(metadata[:2],'little')
        flip,row,attr,oam_index = metadata[2:]
        assert cpu[0x202+oam_index*4] == attr
        assert flip == bool(attr & 64) == bool(original[4] & 1)
        assert original[:2] == bytes((rom.chr[tile*16+row],rom.chr[tile*16+row+8]))
        assert bool(attr & 32) == bool(original[4] & 2)
        record = bytearray(original)
        record[:2] = planes[index*2:index*2+2]
        record[4] &= ~1  # Fetcher already performed H flip on AVR.
        record[8:11] = palette[(attr & 3)*3:(attr & 3)*3+3]
        assert record[8:11] == original[8:11], 'native sprite palette'
        record[3] = 0
        record[12:20] = bytes(8)
        for pixel,dest in patches:
            x = dest-(8-record[5]) if dest < 64 else dest-64+record[5]
            record[12+x] = native_bg[pixel]
            if native_opacity[pixel]:
                record[3] |= 128 >> x
        assert record[3] == original[3] and record[12:20] == original[12:20], 'native original BG inputs'
        assert expected_row(record,initial) == expected_row(original,initial), 'native sprite fetch'
        updated.append((bytes(record),initial,patches))
    probe['commands'] = updated
    probe['background'] = bytearray(native_bg)
    # This measured peak has no behind-BG sprites, so no per-sprite BG row
    # preparation is omitted from the selected component subtotal. Other
    # priority cases remain separately covered by the primitive suite.
    assert not any(r[0][4] & 2 for r in updated)
    elf = sprites_path.parent/'rgb-blit.elf'
    assert digest(elf) == sprites['fixture_elf_sha256']
    sy = {p[2]:int(p[0],16) for line in subprocess.check_output(
          [a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split()) == 3}
    out = ROOT/'data/tests/rgb-pixel-pipeline'
    with Emulator(a.emulator,elf.with_suffix('.uze'),out/'emulator') as emu:
        def stop(name):
            emu.command(f'RUN_TO {sy[name]//2}');emu.wait()
            state = emu.command('READ_REGS')
            assert state['pc'] & 32767 == sy[name]//2
            return state
        stop('rgb_ready')
        result, = replay(emu,sy,stop,[probe],0)
    parts = bg['scenes']['tas-peak']
    component_clocks = dict(
        bg_palette=parts['native_bg_palette_call_clocks'],
        sprite_palette=parts['native_sprite_palette_call_clocks'],
        bg_tile_copies=parts['native_background_copy_call_clocks'],
        sprite_chr_fetch_and_flip=parts['native_sprite_fetch_call_clocks'],
        sprite_row_blits=result['native_row_call_clocks'])
    report = dict(passed=True,scope=__doc__,rom_sha256=rom.digest,movie_frame=peak['movie_frame'],
        sources={str(p.relative_to(ROOT)):digest(p) for p in
                 (Path(__file__).resolve(),sprites_path,bg_path,peak_path)},
        scene_input_sha256=bindings,pixels=result['pixels'],sprite_cells=probe['touched_tiles'],
        sprite_rows=len(updated),native_component_call_clocks=component_clocks,
        native_component_subtotal=sum(component_clocks.values()),
        source_background_pixels_native=True,source_background_opacity_native=True,
        sprite_palette_conversion_native=True,sprite_chr_fetch_and_flip_native=True,
        expanded_sprite_atlas=False,background_expansion_cost_is_modeled=False,
        fixture_reuses_scratch_tiles=True,live_memory_layout_qualified=False,
        cache_hits_used=False,production_runtime_changed=False,full_frame_qualified=False,
        physical_raster_qualified=False,native_gameplay_tas_qualified=False,
        sram_accounting=dict(rgb_tile_bytes=probe['touched_tiles']*64,
            bg_pair_table_bytes=128,sprite_palette_bytes=12,
            tile_and_palette_bytes=probe['touched_tiles']*64+140,
            bytes_left_for_state_and_stack=4096-probe['touched_tiles']*64-140,
            current_device_context_bytes=60,current_bss_bytes=110,current_reserved_stack_bytes=278,
            shortfall_with_current_reserves=probe['touched_tiles']*64+140+60+110+278-4096,
            assumes_hot_416_bytes_phase_shared=True,assumes_map_and_restore_metadata_in_spi=True,
            live_allocation_qualified=False),
        excludes=['geometry','address selection','admission','allocation','map/restore handling',
                  'state/SPI transfers','game logic','physical raster'])
    write_if_changed(out/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS native pixel pipeline:',report['pixels'],'pixels,',report['sprite_cells'],
          'cells;',component_clocks,'subtotal',report['native_component_subtotal'],flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator',required=True)
    parser.add_argument('--avr-prefix',default='avr-')
    main(parser.parse_args())
