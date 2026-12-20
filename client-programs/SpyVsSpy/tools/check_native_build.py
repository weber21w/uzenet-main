#!/usr/bin/env python3
"""Fail the build on ROM round-trip, extraction, package, or SRAM regressions."""
import argparse
import json
import struct
import subprocess
import zlib
from hashlib import sha256
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from tile_encoding import pair_tables, stream_pair_tables, stream_foreground_tables


def main(args):
    rom = Rom.read(source_rom())
    out = ROOT / "default"
    if args.roundtrip:
        check_roundtrip(out, rom)
    manifest = json.loads((ROOT / "data/manifest.json").read_text())
    assert manifest["source_sha256"] == rom.digest
    for path, entry in manifest["files"].items():
        value = (ROOT / "data" / path).read_bytes()
        assert len(value) == entry["size"] and sha256(value).hexdigest() == entry["sha256"], path
    chunky = (ROOT / "data/chr-4bpp.bin").read_bytes()
    decoded = bytes(pixel for byte in chunky for pixel in (byte & 15, byte >> 4))
    assert decoded == b"".join(chr_pixels(rom.chr)), "CHR conversion lost source pixels"
    encode, indices = pair_tables()
    assert len(encode) == 225
    for pair, offset in encode.items():
        assert indices[offset:offset+2] == bytes([pair & 15, pair >> 4])
    foreground, walk = stream_foreground_tables()
    assert len(foreground)==256 and walk[256]==walk[0]
    for pair,offset in foreground.items():
        assert walk[offset:offset+2]==bytes([pair&15,pair>>4])
    assert (ROOT/'data/stream/foreground-pair-encode.bin').read_bytes()==bytes(foreground[i] for i in range(256))
    assert (ROOT/'data/stream/foreground-pair-indices.bin').read_bytes()==walk[:256]
    background, walk = stream_pair_tables()
    for pair,offset in background.items():
        assert walk[offset:offset+2]==bytes([pair&3,pair>>2])
    assert (ROOT/'data/stream/pair-indices.bin').read_bytes()==walk[:16]
    payload = (ROOT / "data/SpyVsSpy.dat").read_bytes()
    assert struct.unpack_from("<8sHHI", payload) == (b"SPYDATA\0", 1, 5, 96)
    sections = [(b"PRG ", rom.prg), (b"CHR ", rom.chr), (b"4BPP", chunky),
                (b"META", (ROOT / "data/metasprites/catalog.bin").read_bytes()),
                (b"DCMD", (ROOT / "data/metasprites/commands.bin").read_bytes())]
    cursor = 96
    for i, (expected_tag, expected) in enumerate(sections):
        tag, offset, size, crc = struct.unpack_from("<4sIII", payload, 16 + i * 16)
        assert tag == expected_tag and offset == cursor and size == len(expected), "Payload directory layout"
        assert payload[offset:offset + size] == expected and zlib.crc32(expected) == crc, tag
        cursor += size
    assert len(payload) == cursor, "Payload trailing/truncated bytes"
    uze = (out / f"{args.target}.uze").read_bytes()
    assert uze[:8] == b"UZEBOX\x01\0", "Unexpected UZE marker/version/target"
    size = struct.unpack_from("<I", uze, 8)[0]
    assert 0 < size <= 61440, "AVR program overlaps bootloader"
    assert struct.unpack_from("<I", uze, 334)[0] == zlib.crc32(uze[512:512 + size]), "UZE CRC mismatch"
    assert struct.unpack_from("<I", uze, 405)[0] == len(payload), "dependency= missing/incorrect"
    assert uze[512 + size:0xf200] == b"\xff" * (61440 - size), "Padding differs"
    assert len(uze) == 0xf200 + len(payload) and uze[0xf200:] == payload, "Attached payload differs"
    symbols = {}
    for line in subprocess.check_output([args.avr_prefix+"nm", "-n", str(out / f"{args.target}.elf")], text=True).splitlines():
        parts = line.split()
        if len(parts) == 3:
            symbols[parts[2]] = int(parts[0], 16)
    storage = "spy_storage_status" in symbols
    stream = "spy_video_stream" in symbols
    if storage:
        for name in ("spy_storage_start", "spy_storage_cache", "spy_sd_init", "spy_fat_mount", "spy_fat_open",
                     "spy_cold_title", "spy_gfx_title_d654", "spy_gfx_service_8f37", "spy_data_read", "spy_ppu_tick_930c",
                     "spy_palette_select_c539", "spy_palette_clear_8f87", "spy_ppu_fill_2007", "spy_palette_delay"):
            assert name in symbols, ("Missing resident storage implementation", name)
        assert "spy_native_map" not in symbols and "spy_title_oam" not in symbols, "Storage title must use native-produced map/OAM"
        assert "spy_title_source_palettes" not in symbols, "Storage title must initialize palettes through native source $C539"
    assert symbols["ram_tiles"] == 0x800100
    if stream:
        assert symbols["palette"] == 0x800c00
        assert symbols["spy_stream_bg_palettes"] == 0x800800
        assert symbols["spy_stream_fg_wrap"] == 0x800d00
        assert symbols["spy_stream_cells"] == 0x800d01
        assert "spy_fixed_rom_tiles" not in symbols and "vram" not in symbols
        for name in ("spy_stream_background", "spy_stream_metadata", "spy_stream_sprites",
                     "spy_runtime_begin_9a00", "spy_runtime_initial_sprites", "spy_game_init_84f3"):
            assert name in symbols, ("Missing native runtime stage", name)
    else:
        assert symbols["palette"] == 0x800800
        assert symbols["vram"] == 0x800900
        assert symbols["spy_fixed_rom_tiles"] == 0x1000
    assert symbols["__bss_start"] == 0x800d00
    end = max(symbols.get(n, 0) for n in ("__bss_end", "__data_end", "__noinit_end", "_end")) - 0x800000
    assert end <= (0x1040 if stream else 0x1000), "Insufficient static stack headroom"
    path = "title/vram.bin" if args.title else "native-vram.bin"
    vram = (ROOT / "data" / path).read_bytes()
    assert len(vram) == 990 and all(8 <= tile <= 63 or 128 <= tile <= 255 for tile in vram)
    assert vram[32::33] == bytes([63])*30, "Every row needs a black guard"
    palette_path = "title/palette.bin" if args.title else "native-palette.bin"
    assert (ROOT / "data" / palette_path).read_bytes()[254:] == b"\0\0", "Guard colors must be black"
    cache_path = "title/ram-tiles.bin" if args.title else "native-cache-pages.bin"
    pages = (ROOT / "data" / cache_path).read_bytes()
    assert len(pages) % 1792 == 0
    for offset in range(0, len(pages), 1792):
        assert pages[offset+1760:offset+1792] == bytes([254])*32, "Guard tile encoding"
    if args.title:
        assert manifest["title"]["ram_tiles"] <= 55
    report = {"rom_sha256": rom.digest, "uze_sha256": sha256(uze).hexdigest(),
              "program_bytes": size, "payload_bytes": len(payload), "uze_bytes": len(uze),
              "static_sram_bytes": end - 0x100, "stack_headroom_bytes": 0x1100 - end,
              "ram_tiles_reserved": 56, "drawable_ram_tiles": 55,
              "video": "native 256x240, SPI backgrounds + sixteen-color 4bpp cache" if stream else "native 256x240, encoded 4bpp tile pairs, 15-color maximum",
              "streamed_runtime": stream,
              "runtime": "AVR assembly only", "title": args.title,
              "resident_storage_enabled": storage,
              "native_source_graphics_producers": storage,
              "native_source_palette_initialization": storage,
              "title_runtime_sprite_composition": args.title and manifest["title"]["runtime_sprite_composition"],
              "checks": ["manifest hashes", "all 512 CHR tile pixels", "all 225 legacy / 256 foreground / 16 background pairs",
                         "payload directory/CRC", "UZE CRC/padding/attached payload", "flash/SRAM limits"],
              "rom_roundtrip_checked": args.roundtrip,
              "gameplay_implemented": False, "networking_implemented": False}
    write_if_changed(ROOT / f"data/{args.target}-build-report.json", json.dumps(report, indent=2) + "\n")
    print(f"PASS: native {args.target}, padded UZE + payload; {size} flash bytes, "
          f"{report['stack_headroom_bytes']} bytes stack headroom")


def check_roundtrip(out, rom):
    assert (out / "obj/rebuilt.prg").read_bytes() == rom.prg, "PRG reassembly differs"
    rebuilt = ((ROOT / "data/source/header.bin").read_bytes() +
               (out / "obj/rebuilt.prg").read_bytes() + (ROOT / "data/source/chr.bin").read_bytes())
    assert rebuilt == rom.raw, "Full iNES round-trip differs"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", required=True)
    parser.add_argument("--title", action="store_true")
    parser.add_argument("--roundtrip", action="store_true")
    parser.add_argument("--avr-prefix", default="avr-")
    main(parser.parse_args())
