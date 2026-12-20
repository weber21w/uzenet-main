#!/usr/bin/env python3
"""Validate the complete 256x240 native raster using uncropped DAC beam data."""
import argparse
import json
import subprocess
import struct
import zlib
from pathlib import Path
from PIL import Image
from emulator import Emulator
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from tile_encoding import pair_tables

WIDTHS = (6, 6, 5, 6, 6, 6, 5, 6)
COLORS = (0, 0x52, 0xad, 255)


def main(args):
    directory = ROOT / "data/raster256"
    tiles = chr_pixels(Rom.read(source_rom()).chr)
    vram = (ROOT / "data/native-vram.bin").read_bytes()
    encoded_pages = (ROOT / "data/native-cache-pages.bin").read_bytes()
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        ["avr-nm", "-n", str(ROOT / "default/Spy256.elf")], text=True).splitlines() if len(p := line.split()) == 3}
    palette = (ROOT / "data/native-palette.bin").read_bytes()
    pair_encode, _ = pair_tables()
    report = {"passed": False, "pages": [], "geometry_fixtures": []}
    full = bytearray()
    total_pixels = 0

    with Emulator(args.emulator, ROOT / "default/Spy256.uze", directory) as emu:
        emu.frames(200)
        assert emu.memory("SRAM", 0x800, 256) == palette
        assert emu.memory("SRAM", 0x900, 990) == vram
        emu.command("VIDEO_BEAM ENABLE")

        def beam(y):
            emu.command(f"RASTER_BREAK SET {y+9} 1800")
            emu.wait()
            value = emu.command("VIDEO_BEAM READ 0 1820")
            assert value["row_pulse"] == y + 9 and value["valid_cycles"] >= 1800
            return value

        def set_memory(region, address, values):
            for offset in range(0, len(values), 128):
                part = values[offset:offset+128]
                emu.command(f"WRITE_MEM {region} {address+offset} " + " ".join(map(str, part)))

        for page in range(10):
            actual_page = emu.memory("SRAM", symbols["spy_page"] & 4095, 1)
            assert actual_page == bytes([page]), ("Page selection", page, actual_page)
            assert emu.memory("SRAM", 0x100, 1792) == encoded_pages[page*1792:(page+1)*1792]
            previous = None
            rows = range(240) if page == 0 else range(17*8, 22*8)
            for y in rows:
                expected = bytearray()
                pixels = bytearray()
                for x in range(256):
                    index = vram[(y // 8)*33 + x // 8]
                    source = index - 128 if index >= 128 else page * 55 + index - 8
                    blank = index == 63 or source >= 512
                    color = 0 if blank else tiles[source][(y % 8)*8 + x % 8]
                    pixels.append(COLORS[color])
                    expected.extend([COLORS[color]] * WIDTHS[x % 8])
                value = beam(y)
                actual = bytes(value["pixels"][299:1771])
                if actual != expected:
                    mismatches = [(i, actual[i], expected[i]) for i in range(1472) if actual[i] != expected[i]]
                    raise AssertionError(("Raster pixel mismatch", page, y, mismatches[:15]))
                assert value["pixels"][1771:1800] == [0]*29, ("Extra tile leaked", page, y)
                if previous is not None:
                    assert value["line_start_abs"] - previous == 1820, ("HSync cadence", page, y)
                previous = value["line_start_abs"]
                total_pixels += 256
                if page == 0:
                    full.extend(pixels)
            emu.command("RASTER_BREAK CLEAR")
            report["pages"].append({"page": page, "matched_rows": len(rows)})
            print(f"PASS: raster page {page}, {len(rows)} uncropped rows", flush=True)
            emu.command("SET_INPUT 0 128 4")
            emu.frames(4)
            emu.command("CLEAR_INPUT 0")
            emu.frames(4)
        assert emu.memory("SRAM", symbols["spy_page"] & 4095, 1) == b"\0"
        # Full-field solid fixtures make both extreme pixels and all 240 rows
        # observable, independent of transparent margins in the original art.
        for kind, tile_id, region, address in (("RAM", 8, "SRAM", 0x100),):
            set_memory("SRAM", 0x900, (bytes([tile_id])*32+b"\x3f")*30)
            set_memory(region, address, bytes([pair_encode[0x11]])*32)
            for y in range(240):
                value = beam(y)
                assert value["pixels"][299:1771] == [0x52]*1472, ("Full-width solid span", kind, y)
                assert value["pixels"][1771:1800] == [0]*29, ("Solid cutoff", kind, y)
            emu.command("RASTER_BREAK CLEAR")
            report["geometry_fixtures"].append({"type": kind, "logical_width": 256,
                                                "logical_height": 240, "active_cycles": 1472})
    # Patch only tile bytes in an isolated cartridge fixture before launch.
    # The tested raster code is unchanged; no runtime flash writes are needed.
    fixture = bytearray((ROOT / "default/Spy256.uze").read_bytes())
    fixture[512+0x1000:512+0x1020] = bytes([pair_encode[0x11]])*32
    size = struct.unpack_from("<I", fixture, 8)[0]
    struct.pack_into("<I", fixture, 334, zlib.crc32(fixture[512:512+size]))
    write_if_changed(directory / "solid-rom.uze", fixture)
    with Emulator(args.emulator, directory / "solid-rom.uze", directory / "solid-rom") as emu:
        emu.frames(200)
        emu.command("VIDEO_BEAM ENABLE")
        set_memory("SRAM", 0x900, (bytes([128])*32+b"\x3f")*30)
        for y in range(240):
            value = beam(y)
            assert value["pixels"][299:1771] == [0x52]*1472, ("Full-width ROM solid span", y)
            assert value["pixels"][1771:1800] == [0]*29, ("ROM solid cutoff", y)
        emu.command("RASTER_BREAK CLEAR")
    report["geometry_fixtures"].append({"type": "ROM", "logical_width": 256,
                                        "logical_height": 240, "active_cycles": 1472})
    report["passed"] = True
    rgb = bytes(channel for value in full for channel in (
        (value & 7)*255//7, ((value >> 3) & 7)*255//7, (value >> 6)*255//3))
    Image.frombytes("RGB", (256, 240), rgb).save(directory / "full-frame.png")
    report.update({"exact_source_pixels": total_pixels, "line_cycles": 1820,
                   "pixel_intervals": WIDTHS, "runtime_languages": ["AVR assembly"],
                   "notes": "Beam rows captured from stable diagnostic fields; hardware/audio/network timing not established"})
    write_if_changed(directory / "report.json", json.dumps(report, indent=2) + "\n")
    print(f"PASS: 256x240, 1820-cycle HSync, {total_pixels} exact source pixels, all-RAM/all-ROM solid fields")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", required=True)
    main(parser.parse_args())
