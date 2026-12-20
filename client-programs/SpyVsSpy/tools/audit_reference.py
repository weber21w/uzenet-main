#!/usr/bin/env python3
"""Measure palette and composed-tile demand in captured original NES scenes.

Captures are verification evidence, never asset-generation inputs. The bank
model is hypothetical per checkpoint; it does not prove a static bank layout
works for every room or that composition fits a hardware frame budget.
"""
import argparse
from collections import Counter, defaultdict
from hashlib import sha256
import json
from pathlib import Path
from PIL import Image
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from title_assets import TITLE_REFERENCE_RGB


def picture(tiles, cpu, ppu):
    control, mask = cpu[:2]
    if control & 32 or mask & 0xe1:
        raise ValueError("Audit decoder needs extension for 8x16 sprites, emphasis or grayscale")
    base = 0x2000+(control & 3)*1024
    background_values = bytearray(256*240)
    pixels = bytearray(256*240)
    for y in range(240):
        for x in range(256):
            attribute = ppu[base+960+(y//32)*8+x//32]
            shift = (((y//8) & 2) | (((x//8) & 2) >> 1))*2
            value = 0
            if mask & 8 and (x >= 8 or mask & 2):
                tile = ((control >> 4) & 1)*256+ppu[base+(y//8)*32+x//8]
                value = tiles[tile][(y % 8)*8+x % 8]
            background_values[y*256+x] = value
            palette_index = ((attribute >> shift) & 3)*4+value if value else 0
            pixels[y*256+x] = ppu[0x3f00+palette_index] & 63
    background = bytes(pixels)
    owned = bytearray(256*240)
    changed_cells = set()
    for y in range(240):
        # PPU sprite evaluation retains the first eight intersecting records,
        # even if their opaque pixels will not cover the current X coordinate.
        visible = [cpu[0x200+i:0x204+i] for i in range(0, 256, 4)
                   if cpu[0x200+i]+1 <= y < cpu[0x200+i]+9][:8]
        for y0, tile, attribute, x0 in visible:
            for dx in range(8):
                x = x0+dx
                if x >= 256 or not mask & 16 or x < 8 and not mask & 4:
                    continue
                sx = 7-dx if attribute & 64 else dx
                sy = 7-(y-y0-1) if attribute & 128 else y-y0-1
                value = tiles[((control >> 3) & 1)*256+tile][sy*8+sx]
                offset = y*256+x
                if not value or owned[offset]:
                    continue
                owned[offset] = 1
                if attribute & 32 and background_values[offset]:
                    continue
                pixels[offset] = ppu[0x3f10+(attribute & 3)*4+value] & 63
                if pixels[offset] != background[offset]:
                    changed_cells.add((x//8, y//8))
    return background, bytes(pixels), len(changed_cells)


def patterns(pixels):
    return [bytes(pixels[(y+j)*256+x+i] for j in range(8) for i in range(8))
            for y in range(0, 240, 8) for x in range(0, 256, 8)]


def main(args):
    reference = Path(args.reference).resolve()
    metadata = json.loads((reference / "report.json").read_text())
    rom = Rom.read(source_rom())
    assert metadata["rom_sha256"] == rom.digest
    tiles = chr_pixels(rom.chr)
    scenes = []
    for name in sorted({Path(path).stem for path in metadata["captures"]}):
        for extension in ("cpu", "ppu", "png"):
            path = f"{name}.{extension}"
            assert metadata["captures"][path] == sha256((reference / path).read_bytes()).hexdigest(), path
        cpu = (reference / f"{name}.cpu").read_bytes()
        ppu = (reference / f"{name}.ppu").read_bytes()
        assert len(cpu) == 65536 and len(ppu) == 16384
        background, pixels, sprite_cells = picture(tiles, cpu, ppu)
        bg_patterns, composed = patterns(background), patterns(pixels)
        bank = {tile for tile, _ in Counter(bg_patterns).most_common(128)}
        ram = len(set(composed)-bank)
        screenshot = Image.open(reference / f"{name}.png").convert("RGB")
        assert screenshot.size == (256, 224)
        known, unmapped = 0, set()
        observed = defaultdict(Counter)
        for index, (code, rgb) in enumerate(zip(pixels[8*256:232*256], screenshot.getdata())):
            observed[code][rgb] += 1
            if code in TITLE_REFERENCE_RGB:
                assert rgb == TITLE_REFERENCE_RGB[code], ("Known reference-color pixel", name, index, code, rgb)
                known += 1
            else:
                unmapped.add(code)
        # Mapping consistency is diagnostic only; unknown RGB codes have not
        # acquired an independent reference simply by observing this image.
        conflicts = sum(sum(counts.values())-counts.most_common(1)[0][1] for counts in observed.values())
        scenes.append({"name": name, "visible_nes_palette_codes": sorted(set(pixels)),
                       "visible_colors": len(set(pixels)), "background_patterns": len(set(bg_patterns)),
                       "composed_patterns": len(set(composed)), "sprite_modified_cells": sprite_cells,
                       "ram_patterns_with_hypothetical_background_bank": ram,
                       "fits_current_capacity_at_checkpoint": ram <= 55 and len(set(pixels)) <= 15,
                       "known_reference_rgb_pixels_matched": known, "unmapped_nes_rgb_codes": sorted(unmapped),
                       "observed_color_mapping_conflicts": conflicts})
    report = {"rom_sha256": rom.digest, "scenes": scenes,
              "bank_model": "128 most-frequent background patterns selected separately for each checkpoint",
              "scope": "selected captures only; does not establish a resident bank plan, full-game bounds or render cost",
              "captures_are_build_inputs": False}
    write_if_changed(ROOT / "data/reference/video-budget.json", json.dumps(report, indent=2)+"\n")
    for scene in scenes:
        print(f"{scene['name']}: {scene['visible_colors']} colors, {scene['background_patterns']} background patterns, "
              f"{scene['ram_patterns_with_hypothetical_background_bank']} RAM patterns under per-checkpoint bank model")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", default=ROOT / "data/reference")
    main(parser.parse_args())
