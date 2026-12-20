#!/usr/bin/env python3
"""Check resident ROM-bank selection without altering the raster's cycle budget.

Synthetic cartridge bytes are created before launch in unused application flash.
The running program never writes flash. No game art comes from this fixture.
"""
import argparse
import json
import struct
import subprocess
import zlib
from emulator import Emulator
from rom import ROOT, write_if_changed
from tile_encoding import pair_tables
from check_raster256 import WIDTHS


def main(args):
    directory = ROOT / "data/raster256/banks"
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        ["avr-nm", "-n", str(ROOT / "default/Spy256.elf")], text=True).splitlines() if len(p := line.split()) == 3}
    fixture = bytearray((ROOT / "default/Spy256.uze").read_bytes())
    size = struct.unpack_from("<I", fixture, 8)[0]
    assert size <= 0x7000, "Choose unused fixture banks after inspecting new executable layout"
    encode, indices = pair_tables()
    colors = bytes(i*17 for i in range(15))
    patterns = {}
    def tile(bank, index):
        return bytes((bank+index+y*3+x) % 15 for y in range(8) for x in range(8))
    def encoded(pixels):
        return bytes(encode[pixels[i] | (pixels[i+1] << 4)] for i in range(0, 64, 2))
    for bank in range(7, 15):
        patterns[bank] = [tile(bank, index) for index in range(128)]
        data = b"".join(map(encoded, patterns[bank]))
        fixture[512+bank*4096:512+(bank+1)*4096] = data
    struct.pack_into("<I", fixture, 8, 61440)
    struct.pack_into("<I", fixture, 334, zlib.crc32(fixture[512:0xf200]))
    write_if_changed(directory / "banks.uze", fixture)
    vram = b"".join(bytes(8 if x % 4 == 0 else 128+(y*24+x-x//4-1) % 128
                             for x in range(32)) + b"\x3f" for y in range(30))
    ram = tile(3, 0)
    count = 0
    with Emulator(args.emulator, directory / "banks.uze", directory / "emulator") as emu:
        emu.frames(200)
        def write(address, data):
            for offset in range(0, len(data), 128):
                emu.command(f"WRITE_MEM SRAM {address+offset} " + " ".join(map(str, data[offset:offset+128])))
        write(0x800, bytes(colors[index] for index in indices[:254])+b"\0\0")
        write(0x100, encoded(ram))
        write(0x900, vram)
        emu.command("VIDEO_BEAM ENABLE")
        for bank in range(7, 15):
            write(symbols["spy_rom_bank_xor"] & 65535, bytes([(bank << 4) ^ 0x10]))
            emu.frames(2)
            previous = None
            for y in range(48):
                emu.command(f"RASTER_BREAK SET {y+9} 1800")
                emu.wait()
                beam = emu.command("VIDEO_BEAM READ 0 1820")
                expected = bytearray()
                for x in range(256):
                    index = vram[(y//8)*33+x//8]
                    pixels = ram if index == 8 else patterns[bank][index-128]
                    expected.extend([colors[pixels[(y % 8)*8+x % 8]]]*WIDTHS[x % 8])
                actual = bytes(beam["pixels"][299:1771])
                assert actual == expected, ("ROM bank pixels", bank, y, [(i, actual[i], expected[i]) for i in range(1472) if actual[i] != expected[i]][:25], "bank", emu.memory("SRAM", symbols["spy_rom_bank_xor"] & 65535, 1))
                assert beam["pixels"][1771:1800] == [0]*29, ("Bank cutoff", bank, y, beam["pixels"][1760:1800])
                if previous is not None:
                    assert beam["line_start_abs"]-previous == 1820, ("Bank line cadence", bank, y)
                previous = beam["line_start_abs"]
                count += 256
            emu.command("RASTER_BREAK CLEAR")
            print(f"PASS: resident flash bank ${bank*4096:04X}, all 128 tiles and mixed RAM transitions", flush=True)
        # A varying final RAM tile catches the same right-edge failure when
        # the last source uses LD rather than LPM. Solid fields cannot do so.
        write(0x900, (bytes([8])*32+b"\x3f")*30)
        for y in range(8):
            emu.command(f"RASTER_BREAK SET {y+9} 1800")
            emu.wait()
            beam = emu.command("VIDEO_BEAM READ 0 1820")
            expected = bytes(color for x in range(256)
                             for color in [colors[ram[(y % 8)*8+x % 8]]]*WIDTHS[x % 8])
            assert bytes(beam["pixels"][299:1771]) == expected, ("Varying final RAM pixels", y)
            assert beam["pixels"][1771:1800] == [0]*29, ("RAM guard cutoff", y)
            count += 256
        emu.command("RASTER_BREAK CLEAR")
    report = {"passed": True, "synthetic_pixels_matched": count, "flash_banks": list(range(7, 15)),
              "all_tile_ids_checked_per_bank": 128, "palette_colors": 15, "line_cycles": 1820,
              "varying_last_ram_tile_checked": True, "runtime_flash_writes": False,
              "fixture": "synthetic data in unused flash before launch"}
    write_if_changed(directory / "report.json", json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", required=True)
    main(parser.parse_args())
