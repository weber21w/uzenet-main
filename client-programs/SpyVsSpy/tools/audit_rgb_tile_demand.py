#!/usr/bin/env python3
"""Measure sprite composite demand from captured frame-end CPU OAM, not DMA.

This trace is not a complete-game upper bound or native TAS synchronization.
Counts unique touched 8x8 output cells, with source CHR opacity, flips, tall
sprites, exact first-eight admission and the approved unscaled 224x192 art.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct

from rom import ROOT, Rom, source_rom, write_if_changed


def touched_cells(chr_data, control, mask, oam):
    if not mask & 16:
        return frozenset()
    height = 16 if control & 32 else 8
    counts = [0]*240
    cells = set()
    for offset in range(0, 256, 4):
        top, tile, attr, left = oam[offset:offset+4]
        for row in range(height):
            y = top+1+row
            if y >= 240:
                continue
            counts[y] += 1  # Transparent and horizontally clipped sprites count.
            if counts[y] > 8 or not (16 <= y < 112 or 120 <= y < 216):
                continue
            sy = height-1-row if attr & 128 else row
            source = ((tile & 1)*256+(tile & 254)+sy//8 if height == 16
                      else ((control >> 3) & 1)*256+tile)
            at = source*16+sy % 8
            opaque = chr_data[at] | chr_data[at+8]
            output_y = y-16 if y < 112 else y-24
            for x in range(8):
                source_x = x if attr & 64 else 7-x
                if 16 <= left+x < 240 and opaque & (1 << source_x):
                    cells.add((output_y//8, (left+x-16)//8))
    return frozenset(cells)


def main(a):
    rom = Rom.read(source_rom())
    directory = a.reference.resolve()
    metadata = json.loads((directory/'report.json').read_text())
    assert metadata['passed']
    raw = (directory/'frame-ram.bin').read_bytes()
    assert sha256(raw).hexdigest() == metadata['artifacts']['frame-ram.bin']
    assert raw[:8] == b'SPYTAS02' and (len(raw)-8) % 2076 == 0
    # Bind the capture to its original ROM through the retained source image.
    assert Rom.read(directory/'source.nes').digest == rom.digest
    unique = {}
    histogram = Counter()
    peak = dict(sprite_tiles=-1)
    for index, at in enumerate(range(8, len(raw), 2076)):
        header = struct.unpack_from('<7I', raw, at)
        assert header[0] == index
        cpu = raw[at+28:at+2076]
        key = bytes((cpu[0] & 0x28, cpu[1] & 16))+cpu[0x200:0x300]
        if key not in unique:
            unique[key] = touched_cells(rom.chr, key[0], key[1], key[2:])
        count = len(unique[key])
        histogram[count] += 1
        if count > peak['sprite_tiles']:
            peak = dict(capture_index=index, movie_frame_after=header[2], sprite_tiles=count,
                        pixel_bytes_rgb=count*64, pixel_bytes_encoded=count*32,
                        cells=sorted(unique[key]))
    # Independent per-line admission and CHR indexing in the scene probe must
    # yield the same footprint. This also exercises synthetic crowded/tall art.
    from rgb_scene_probe import prepare
    probes, bindings = prepare(rom, a.scenes)
    from check_sparse import scenes
    frames, _ = scenes(rom, a.scenes)
    expected = {p['name']: p['touched_tiles'] for p in probes}
    for name, cpu, ppu in frames:
        if name in expected:
            assert len(touched_cells(rom.chr, cpu[0], cpu[1], cpu[0x200:0x300])) == expected[name], name
    result = dict(passed=True, scope=__doc__, rom_sha256=rom.digest,
        sources={str(Path(__file__).relative_to(ROOT)): sha256(Path(__file__).read_bytes()).hexdigest(),
                 'tools/rgb_scene_probe.py': sha256((ROOT/'tools/rgb_scene_probe.py').read_bytes()).hexdigest(),
                 'tools/check_sparse.py': sha256((ROOT/'tools/check_sparse.py').read_bytes()).hexdigest()},
        capture_report_sha256=sha256((directory/'report.json').read_bytes()).hexdigest(),
        capture_ram_sha256=sha256(raw).hexdigest(), frames=sum(histogram.values()),
        unique_oam_configurations=len(unique), peak=peak,
        histogram={str(k): v for k, v in sorted(histogram.items())},
        independent_scene_checks=len(expected), scene_input_sha256=bindings,
        includes_dynamic_background_ram_tiles=False, hardware_dma_oam_captured=False,
        complete_game_bound=False, native_tas_synchronization_qualified=False)
    write_if_changed(a.output, json.dumps(result, indent=2)+'\n')
    print(f"PASS CPU-OAM demand: {result['frames']} frames, {len(unique)} unique configurations; "
          f"peak {peak['sprite_tiles']} RGB tiles ({peak['pixel_bytes_rgb']} bytes); "
          f"{len(expected)} independent scene checks", flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference', type=Path, default=ROOT/'data/tas/reference')
    parser.add_argument('--scenes', default=str(ROOT/'data/reference'))
    parser.add_argument('--output', type=Path, default=ROOT/'data/analysis/rgb-tile-demand/report.json')
    main(parser.parse_args())
