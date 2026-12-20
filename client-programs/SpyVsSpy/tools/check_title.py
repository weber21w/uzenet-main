#!/usr/bin/env python3
"""Check ROM-decoded title assets and the native AVR full-picture output."""
import argparse
import json
import subprocess
from pathlib import Path
from hashlib import sha256
from PIL import Image
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed
from title_assets import TITLE_REFERENCE_RGB
from check_raster256 import WIDTHS


def main(args):
    directory = ROOT / "data/title/emulator"
    expected = (ROOT / "data/title/pixels-dac.bin").read_bytes()
    full = bytearray()
    previous = None
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        ["avr-nm", "-n", str(ROOT / f"default/{args.target}.elf")], text=True).splitlines() if len(p := line.split()) == 3}
    storage = "spy_storage_status" in symbols
    producers = "spy_cold_title" in symbols
    with Emulator(args.emulator, ROOT / f"default/{args.target}.uze", directory,
                  filename="SpyVsSpy.uze" if storage else "fixture.uze") as emu:
        if storage:
            emu.command(f"RUN_TO {symbols['main']//2}")
            emu.wait()
            emu.command("SD_RESET")
        emu.frames(200)
        if storage:
            assert emu.memory("SRAM", symbols["spy_storage_status"] & 65535, 1) == b"\0", "Resident asset loading failed"
            payload = (ROOT / "data/SpyVsSpy.dat").read_bytes()
            assert emu.memory("SPIRAM", 0, len(payload)) == payload, "Resident SPI cache differs"
            if producers:
                assert emu.memory("SPIRAM", 0x15000, 1024) == (ROOT / "data/title/nametable.bin").read_bytes(), "Native-produced title nametable differs"
                assert emu.memory("SPIRAM", 0x10200, 256) == (ROOT / "data/title/oam-all.bin").read_bytes(), "Native-published title OAM differs"
                assert emu.memory("SPIRAM", 0x1007b, 1) == b"\0", "OAM publication must reset the staging count"
                bg = (ROOT / "data/title/background-palette.bin").read_bytes()
                sprites = (ROOT / "data/title/sprite-palette.bin").read_bytes()
                assert emu.memory("SPIRAM", 0x1055a, 32) == sprites+bg, "Native source palette state differs"
                assert emu.memory("SPIRAM", 0x10100, 32) == sprites+bg, "Native source palette upload buffers differ"
        assert emu.memory("SRAM", symbols["spy_title_status"] & 65535, 1) == b"\0", "Title composition failed"
        used = emu.memory("SRAM", symbols["spy_cache_used"] & 65535, 1)[0]
        pinned = emu.memory("SRAM", symbols["spy_pinned_tiles"] & 65535, 1)[0]
        assert used > 0 and used+pinned <= 55, "Title must use the native sprite cache"
        assert emu.memory("SRAM", symbols["spy_oam"] & 65535, 256) == (ROOT / "data/title/oam-all.bin").read_bytes()
        emu.command("VIDEO_BEAM ENABLE")
        for y in range(240):
            emu.command(f"RASTER_BREAK SET {y+9} 1800")
            emu.wait()
            beam = emu.command("VIDEO_BEAM READ 0 1820")
            row = expected[y*256:(y+1)*256]
            expanded = bytes(color for x, value in enumerate(row) for color in [value]*WIDTHS[x % 8])
            actual = bytes(beam["pixels"][299:1771])
            assert actual == expanded, ("Native title pixels", y,
                [(x, actual[x], expanded[x]) for x in range(1472) if actual[x] != expanded[x]][:10])
            assert beam["pixels"][1771:1800] == [0]*29, ("Title right-edge cutoff", y)
            if previous is not None:
                assert beam["line_start_abs"] - previous == 1820, ("Title line cadence", y)
            previous = beam["line_start_abs"]
            # Convert the actual beam samples, not a host-drawn substitute.
            offset = 0
            for x in range(256):
                full.append(actual[offset + WIDTHS[x % 8]//2])
                offset += WIDTHS[x % 8]
        emu.command("RASTER_BREAK CLEAR")
    rgb = bytes(channel for value in full for channel in (
        (value & 7)*255//7, ((value >> 3) & 7)*255//7, (value >> 6)*255//3))
    Image.frombytes("RGB", (256, 240), rgb).save(directory / "full-frame.png")
    report = {"native_avr_pixels_matched": 61440, "line_cycles": 1820,
              "runtime": "AVR assembly only", "logical_picture": [256, 240],
              "runtime_sprite_composition": True, "dynamic_sprite_cells": used, "pinned_background_tiles": pinned,
              "resident_storage_checked": storage,
              "native_source_graphics_producers_checked": producers,
              "native_source_palette_initialization_checked": producers,
              "original_reference_checked": False, "gameplay_implemented": False}
    if args.reference:
        reference = Path(args.reference)
        metadata = json.loads((reference / "report.json").read_text())
        assert metadata["rom_sha256"] == Rom.read(source_rom()).digest, "Reference title ROM identity"
        for extension in ("cpu", "ppu", "png"):
            name = f"title.{extension}"
            assert metadata["captures"][name] == sha256((reference / name).read_bytes()).hexdigest(), name
        ppu = (reference / "title.ppu").read_bytes()
        cpu = (reference / "title.cpu").read_bytes()
        nametable = (ROOT / "data/title/nametable.bin").read_bytes()
        oam = (ROOT / "data/title/oam.bin").read_bytes()
        assert ppu[0x2000:0x2400] == nametable, "Original NES nametable differs"
        assert cpu[0x200:0x200+len(oam)] == oam, "Original NES sprite records differ"
        source = (ROOT / "data/title/pixels-nes.bin").read_bytes()
        screenshot = Image.open(reference / "title.png").convert("RGB")
        assert screenshot.size == (256, 224), "Expected reference viewport with 8-line top/bottom crop"
        expected_rgb = [TITLE_REFERENCE_RGB[c] for c in source[8*256:232*256]]
        assert list(screenshot.getdata()) == expected_rgb, "Decoded source pixels differ from NES execution"
        report.update({"original_reference_checked": True, "nes_nametable_bytes_matched": 1024,
                       "nes_oam_bytes_matched": len(oam), "nes_reference_pixels_matched": 57344,
                       "reference_screenshot_viewport": "256x224; 8 original rows omitted at top/bottom"})
    report["passed"] = True
    write_if_changed(ROOT / "data/title/report.json", json.dumps(report, indent=2) + "\n")
    print("PASS: complete native title, 61440 AVR pixels and 1820-cycle scanlines" +
          ("; original NES nametable/OAM/57344 viewport pixels also match" if args.reference else ""))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", required=True)
    parser.add_argument("--target", default="SpyTitle")
    parser.add_argument("--reference", help="Directory containing title.cpu/title.ppu/title.png from FCEUX")
    main(parser.parse_args())
