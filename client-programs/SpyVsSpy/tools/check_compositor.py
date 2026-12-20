#!/usr/bin/env python3
"""Execute native sprite composition and scanout against NES scene fixtures.

Original captures are verification inputs only. No captured background, OAM,
or screenshot is used by normal game asset generation. Additional synthetic
PPU states exercise priority, clipping, flips, sprite admission and overflow.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from PIL import Image
from audit_reference import picture
from check_raster256 import WIDTHS
from emulator import Emulator
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from tile_encoding import pair_tables

DIRECTORY = ROOT / "data/tests/compositor"


def compile_scene(rom, cpu, ppu):
    tiles = chr_pixels(rom.chr)
    background, full, _ = picture(tiles, cpu, ppu)
    colors = [ppu[0x3f00] & 63]+sorted((set(background) | set(full))-{ppu[0x3f00] & 63})
    assert len(colors) <= 15, "Scene needs a more capable palette; do not reduce it"
    color_index = {color: i for i, color in enumerate(colors)}
    encode, decode = pair_tables()
    def encoded(pixels):
        return bytes(encode[pixels[i] | (pixels[i+1] << 4)] for i in range(0, 64, 2))
    keys = []
    base = 0x2000+(cpu[0] & 3)*1024
    for ty in range(30):
        for tx in range(32):
            pixels, masks = bytearray(), bytearray()
            tile = tiles[((cpu[0] >> 4) & 1)*256+ppu[base+ty*32+tx]]
            for yy in range(8):
                opacity = 0
                for xx in range(8):
                    x, y = tx*8+xx, ty*8+yy
                    value = tile[yy*8+xx] if cpu[1] & 8 and (x >= 8 or cpu[1] & 2) else 0
                    opacity |= bool(value) << (7-xx)
                    pixels.append(color_index[background[y*256+x]])
                masks.append(opacity)
            keys.append((bytes(pixels), bytes(masks)))
    ordered = [key for key, _ in Counter(keys).most_common()]
    pinned = max(0, len(ordered)-128)
    assert pinned <= 55, "Background needs more than the current cache; preserve it and revise mode"
    ids = {key: i+128 if i < 128 else i-128+8 for i, key in enumerate(ordered)}
    rom_data = b"".join(encoded(key[0]) for key in ordered[:128])
    rom_data += bytes([encode[0]])*(4096-len(rom_data))
    ram_data = b"".join(encoded(key[0]) for key in ordered[128:])
    ram_data += bytes([encode[0]])*(55*32-len(ram_data))+bytes([254])*32
    opacity = bytearray(2048)
    for key, index in ids.items():
        opacity[index*8:index*8+8] = key[1]
    vram = b"".join(bytes(ids[key] for key in keys[y*32:(y+1)*32])+b"\x3f" for y in range(30))
    # Distinct nonblack DAC values preserve every scene color identity while
    # keeping edge cutoff observable. They are not a final NES RGB palette.
    dac = bytes((i+1)*17 for i in range(15))
    palette = bytes(dac[index] for index in decode[:254])+b"\0\0"
    sprite_colors = bytes(color_index.get(ppu[0x3f10+i] & 63, 0) for i in range(16))
    bank = ((cpu[0] >> 3) & 1)*4096
    files = {"rom-tiles.bin": rom_data, "ram-tiles.bin": ram_data, "opacity.bin": bytes(opacity),
             "vram.bin": vram, "palette.bin": palette, "sprite-colors.bin": sprite_colors,
             "chr.bin": rom.chr[bank:bank+4096], "oam.bin": cpu[0x200:0x300],
             "expected.bin": bytes(dac[color_index[color]] for color in full),
             "fixture.inc": f"#define FIXTURE_PINNED {pinned}\n#define FIXTURE_LEFT {bool(cpu[1] & 4)*1}\n#define FIXTURE_ENABLED {bool(cpu[1] & 16)*1}\n".encode()}
    return files, {"pinned_background_tiles": pinned, "background_patterns": len(ordered),
                   "scene_colors": len(colors), "nes_palette_codes": colors}


def synthetic(rom, kind):
    cpu, ppu = bytearray(65536), bytearray(16384)
    cpu[0], cpu[1] = 0, 0x1e if kind != "left-clipped" else 0x18
    tiles = chr_pixels(rom.chr)[:256]
    blank = next(i for i, tile in enumerate(tiles) if not any(tile))
    patterned = next(i for i, tile in enumerate(tiles) if len(set(tile)) == 4 and
                     tile != b"".join(tile[y*8:y*8+8][::-1] for y in range(8)) and
                     tile != b"".join(tile[y*8:y*8+8] for y in reversed(range(8))))
    solid = max(range(256), key=lambda i: sum(bool(v) for v in tiles[i]))
    ppu[0x2000:0x23c0] = bytes(patterned if (x+y) & 1 else solid for y in range(30) for x in range(32))
    ppu[0x3f00:0x3f10] = bytes([15, 15, 17, 22])*4  # opaque value one equals BG RGB
    ppu[0x3f10:0x3f20] = bytes([15, 48, 39, 42])*4
    for index in range(64):
        cpu[0x200+index*4] = 240
    records = [(46, patterned, 32, 47), (46, solid, 0, 47)]
    records += [(79, patterned, flip, 12+i*24) for i, flip in enumerate((0, 64, 128, 192))]
    records += [(0, patterned, 0, 0), (238, patterned, 192, 255)]
    records += [(109, blank, 0, 10+i*16) for i in range(8)]
    records += [(109, solid, 0, 180), (255, solid, 0, 0)]
    if kind == "overflow":
        records = [(8+(i//8)*16, solid, 0, 1+(i % 8)*24) for i in range(64)]
    for index, record in enumerate(records):
        cpu[0x200+index*4:0x204+index*4] = bytes(record)
    if kind == "disabled":
        cpu[1] &= ~16
    return bytes(cpu), bytes(ppu)


def build(args, files):
    for path, data in files.items():
        write_if_changed(DIRECTORY / path, data)
    obj = DIRECTORY / "obj"
    obj.mkdir(parents=True, exist_ok=True)
    flags = ["-mmcu=atmega644", "-Os", "-g", "-ffunction-sections", "-fdata-sections", "-DF_CPU=28636360UL",
             "-I..", "-I"+str(Path(args.kernel).resolve()), "-include", "../src/native_video_config.h", "-x", "assembler-with-cpp"]
    sources = {"video": Path(args.kernel).resolve() / "uzeboxVideoEngineCore.s",
               "mixer": Path(args.kernel).resolve() / "soundMixerNull.s",
               "platform": ROOT / "src/platform.S", "compositor": ROOT / "src/compositor.S",
               "fixture": ROOT / "tests/compositor_fixture.S"}
    objects = []
    for name, source in sources.items():
        path = obj / f"{name}.o"
        subprocess.run([args.avr_prefix+"gcc", *flags, "-c", str(source), "-o", str(path)], cwd=ROOT / "default", check=True)
        objects.append(str(path))
    elf = DIRECTORY / "compositor.elf"
    subprocess.run([args.avr_prefix+"gcc", "-mmcu=atmega644", "-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100",
                    "-T"+str(ROOT / "data/native-raster.ld"), *objects, "-o", str(elf)], check=True)
    subprocess.run([args.avr_prefix+"objcopy", "-O", "ihex", str(elf), str(DIRECTORY / "compositor.hex")], check=True)
    subprocess.run([str(Path(args.packrom).resolve()), str(DIRECTORY / "compositor.hex"),
                    str(DIRECTORY / "compositor.uze"), "../gameinfo.properties"], cwd=ROOT / "default", check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix+"nm", "-n", str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    assert symbols["__bss_end"] <= 0x801000, "Less than 256 bytes of stack headroom"
    return symbols


def main(args):
    rom = Rom.read(source_rom())
    source_paths = ("src/compositor.S", "tests/compositor_fixture.S", "src/platform.S", "videoModeSpy256/scanout.S")
    source_hashes = {path: sha256((ROOT / path).read_bytes()).hexdigest() for path in source_paths}
    fixtures = []
    if not args.synthetic_only:
        reference = Path(args.reference).resolve()
        metadata = json.loads((reference / "report.json").read_text())
        assert metadata["rom_sha256"] == rom.digest
        for name in ("title", "after-a", "right-120", "down-120", "left-120"):
            for suffix in ("cpu", "ppu"):
                path = f"{name}.{suffix}"
                assert metadata["captures"][path] == sha256((reference / path).read_bytes()).hexdigest()
            fixtures.append((name, (reference / f"{name}.cpu").read_bytes(), (reference / f"{name}.ppu").read_bytes(), 0))
    for name in ("priority-flips", "left-clipped", "disabled", "overflow"):
        cpu, ppu = synthetic(rom, name)
        fixtures.append((name, cpu, ppu, 1 if name == "overflow" else 0))
    reports = []
    for name, cpu, ppu, expected_status in fixtures:
        files, report = compile_scene(rom, cpu, ppu)
        report["input_cpu_sha256"] = sha256(cpu).hexdigest()
        report["input_ppu_sha256"] = sha256(ppu).hexdigest()
        symbols = build(args, files)
        def address(symbol):
            return symbols[symbol] & 65535
        with Emulator(args.emulator, DIRECTORY / "compositor.uze", DIRECTORY / name) as emu:
            def stop(symbol):
                emu.command(f"RUN_TO {symbols[symbol]//2}")
                emu.wait()
                return emu.command("READ_REGS")
            beginning = stop("compose_begin")
            end = stop("compose_end")
            assert end["regs"][24] == expected_status, (name, "compose status", end["regs"][24])
            used = emu.memory("SRAM", address("spy_cache_used"), 1)[0]
            first_map = emu.memory("SRAM", 0x900, 990)
            first_ram = emu.memory("SRAM", 0x100, 1792)
            assert first_ram[1760:] == bytes([254])*32, (name, "Guard corrupted")
            assert used+report["pinned_background_tiles"] <= 55
            repeat = stop("compose_repeat_end")
            assert repeat["regs"][24] == expected_status, (name, "repeat status")
            assert emu.memory("SRAM", 0x900, 990) == first_map, (name, "Repeated map differs")
            assert emu.memory("SRAM", 0x100, 1792) == first_ram, (name, "Repeated cache differs")
            stop("compose_restore_end")
            assert emu.memory("SRAM", 0x900, 990) == files["vram.bin"], (name, "Restoration differs")
            assert emu.memory("SRAM", address("spy_cache_used"), 1) == b"\0"
            stop("compose_ready")
            report.update({"name": name, "status": expected_status, "dynamic_cache_cells": used,
                           "composition_avr_cycles": end["cycle"]-beginning["cycle"],
                           "stack_headroom_bytes": 0x801100-symbols["__bss_end"], "pixels_matched": 0})
            if not expected_status:
                emu.frames(200)
                emu.command("VIDEO_BEAM ENABLE")
                expected = files["expected.bin"]
                full = bytearray()
                previous = None
                for y in range(240):
                    emu.command(f"RASTER_BREAK SET {y+9} 1800")
                    emu.wait()
                    beam = emu.command("VIDEO_BEAM READ 0 1820")
                    row = expected[y*256:(y+1)*256]
                    expanded = bytes(color for x, value in enumerate(row) for color in [value]*WIDTHS[x % 8])
                    actual = bytes(beam["pixels"][299:1771])
                    assert actual == expanded, (name, "Native composed pixels", y,
                        [(i, actual[i], expanded[i]) for i in range(1472) if actual[i] != expanded[i]][:12])
                    assert beam["pixels"][1771:1800] == [0]*29, (name, "Cutoff", y)
                    if previous is not None:
                        assert beam["line_start_abs"]-previous == 1820, (name, "Line cadence", y)
                    previous = beam["line_start_abs"]
                    offset = 0
                    for x in range(256):
                        full.append(actual[offset+WIDTHS[x % 8]//2])
                        offset += WIDTHS[x % 8]
                rgb = bytes(c for value in full for c in ((value & 7)*255//7, ((value >> 3) & 7)*255//7, (value >> 6)*255//3))
                Image.frombytes("RGB", (256, 240), rgb).save(DIRECTORY / name / "native-frame.png")
                report["pixels_matched"] = len(full)
            reports.append(report)
            print(f"PASS: {name}: {used} dynamic cells, {report['composition_avr_cycles']} AVR cycles, status {expected_status}", flush=True)
    result = {"passed": True, "rom_sha256": rom.digest, "fixtures": reports,
              "native_source_sha256": source_hashes,
              "native_runtime": "src/compositor.S + native raster/platform, AVR assembly only",
              "scope": "composition correctness and scanout; full gameplay and frame-budget integration pending",
              "total_pixels_matched": sum(report["pixels_matched"] for report in reports)}
    assert source_hashes == {path: sha256((ROOT / path).read_bytes()).hexdigest() for path in source_paths}, "Native source changed during compositor verification"
    write_if_changed(DIRECTORY / "report.json", json.dumps(result, indent=2)+"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", required=True)
    parser.add_argument("--kernel", required=True)
    parser.add_argument("--packrom", required=True)
    parser.add_argument("--avr-prefix", default="avr-")
    parser.add_argument("--reference", default=ROOT / "data/reference")
    parser.add_argument("--synthetic-only", action="store_true")
    main(parser.parse_args())
