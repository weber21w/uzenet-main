#!/usr/bin/env python3
"""Extract lossless source data and diagnostic graphics; no third-party modules."""
import argparse
import json
import struct
import zlib
from hashlib import sha256
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from tile_encoding import pair_tables, stream_pair_tables, stream_foreground_tables
from title_assets import decode_title, compile_title, dac
from nes_colors import NES_REFERENCE_RGB
from metasprites import extract_metasprites
from room_assets import extract_room_data
from world_assets import extract_world_data
from setup_assets import extract_setup_data
from menu_assets import extract_menu_data
from menu_screen_assets import compile_menu_screen
from player_assets import extract_player_data
from mechanism_assets import extract_mechanism_data
from transition_assets import extract_transition_data
from status_assets import extract_status_data
from item_interaction_assets import extract_item_interaction_data
from combat_assets import extract_combat_data
from respawn_assets import extract_respawn_data
from action_assets import extract_action_data
from time_expiry_assets import extract_time_expiry_data
from ai_assets import extract_ai_data
from ending_assets import extract_ending_data
from audio_assets import extract_audio_data
from sparse_format import assets as sparse_assets


def grayscale_png(width, height, pixels):
    def chunk(kind, value):
        return struct.pack(">I", len(value)) + kind + value + struct.pack(">I", zlib.crc32(kind + value))
    scan = b"".join(b"\0" + pixels[y * width:(y + 1) * width] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(scan, 9)) + chunk(b"IEND", b""))


def generate(rom):
    out = ROOT / "data"
    tiles = chr_pixels(rom.chr)
    chunky = bytes(tile[y * 8 + x] | (tile[y * 8 + x + 1] << 4)
                   for tile in tiles for y in range(8) for x in range(0, 8, 2))
    pair_encode, pair_indices = pair_tables()
    native_tiles = bytes(pair_encode[value] for value in chunky)
    native_pages = bytearray()
    for start in range(0, 512, 55):
        page = native_tiles[start * 32:min(start + 55, 512) * 32]
        # The final slot in every page is the blank background tile.
        native_pages.extend(page + bytes([pair_encode[0]]) * (55 * 32 - len(page)) + bytes([254])*32)
    native_map = bytearray([63] * (33 * 30))
    for y in range(8):
        for x in range(16):
            native_map[(y + 3) * 33 + x + 8] = 128 + y * 16 + x
    for y in range(5):
        for x in range(11):
            native_map[(y + 17) * 33 + x + 10] = 8 + y * 11 + x
    diagnostic_colors = bytes([0x00, 0x52, 0xad, 0xff] + [0] * 11)
    title = decode_title(rom)
    title_files, title_metadata = compile_title(title, pair_encode, pair_indices)
    atlas = bytearray(256 * 128)
    for i, tile in enumerate(tiles):
        for y in range(8):
            for x in range(8):
                atlas[(i // 32 * 8 + y) * 256 + i % 32 * 8 + x] = tile[y * 8 + x] * 85
    files = {"source/header.bin": rom.header, "source/prg.bin": rom.prg,
             "source/chr.bin": rom.chr, "chr-4bpp.bin": chunky,
             "direction-table.bin": rom.prg[0x904:0x914],
             # Preserve the entire 8-bit index windows used by original code,
             # including out-of-range values in adversarial oracle fixtures.
             "animation-window.bin": rom.prg[0x914:0xa1c],
             "timer-window.bin": rom.prg[0x331:0x431],
             "boundary-table.bin": rom.prg[0x5aa6:0x5aac],
             "nmi-outline.bin": rom.prg[0x159b:0x16b3],
             "graphics-service-pointers.bin": rom.prg[0xf65:0xf87],
             "graphics-block-pointers.bin": rom.prg[0x11f8:0x1232],
             "native-tiles.bin": native_tiles,
             "native-cache-pages.bin": bytes(native_pages),
             "native-vram.bin": bytes(native_map),
             "native-palette-indices.bin": pair_indices,
             "native-pair-encode.bin": bytes(pair_encode.get(i, 254) for i in range(256)),
             "reverse-bits.bin": bytes(int(f"{i:08b}"[::-1], 2) for i in range(256)),
             "native-palette.bin": bytes(diagnostic_colors[index] for index in pair_indices),
             "title/nametable.bin": title["nametable"],
             "title/sprite-chr.bin": rom.chr[4096:],
             "title/oam.bin": title["oam"],
             "title/pixels-nes.bin": title["pixels"],
             "title/background-palette.bin": title["background_palette"],
             "title/sprite-palette.bin": title["sprite_palette"],
             "chr-atlas.png": grayscale_png(256, 128, atlas)}
    files.update(title_files)
    metasprite_files, metasprite_metadata = extract_metasprites(rom)
    files.update(metasprite_files)
    room_files, room_metadata = extract_room_data(rom)
    files.update(room_files)
    world_files, world_metadata = extract_world_data(rom)
    files.update(world_files)
    setup_files, setup_metadata = extract_setup_data(rom)
    files.update(setup_files)
    menu_files, menu_metadata = extract_menu_data(rom)
    files.update(menu_files)
    screen_files, screen_metadata = compile_menu_screen(rom,pair_encode,pair_indices)
    files.update(screen_files)
    player_files, player_metadata = extract_player_data(rom)
    files.update(player_files)
    mechanism_files, mechanism_metadata = extract_mechanism_data(rom)
    files.update(mechanism_files)
    transition_files, transition_metadata = extract_transition_data(rom)
    files.update(transition_files)
    status_files, status_metadata = extract_status_data(rom)
    files.update(status_files)
    interaction_files, interaction_metadata = extract_item_interaction_data(rom)
    files.update(interaction_files)
    combat_files, combat_metadata = extract_combat_data(rom)
    files.update(combat_files)
    respawn_files, respawn_metadata = extract_respawn_data(rom)
    files.update(respawn_files)
    action_files, action_metadata = extract_action_data(rom)
    files.update(action_files)
    expiry_files, expiry_metadata = extract_time_expiry_data(rom)
    files.update(expiry_files)
    ai_files, ai_metadata = extract_ai_data(rom)
    files.update(ai_files)
    ending_files, ending_metadata = extract_ending_data(rom)
    files.update(ending_files)
    audio_files, audio_metadata = extract_audio_data(rom)
    files.update(audio_files)
    files.update(sparse_assets())
    # Single concatenated dependency payload, with a fixed, versioned directory.
    # Offsets are relative to the payload, which packrom appends at UZE 0xF200.
    sections = [(b"PRG ", rom.prg), (b"CHR ", rom.chr), (b"4BPP", chunky),
                (b"META", metasprite_files["metasprites/catalog.bin"]),
                (b"DCMD", metasprite_files["metasprites/commands.bin"])]
    header_size = 16+len(sections)*16
    payload = bytearray(struct.pack("<8sHHI", b"SPYDATA\0", 1, len(sections), header_size))
    offset = header_size
    section_info = []
    for tag, value in sections:
        payload.extend(struct.pack("<4sIII", tag, offset, len(value), zlib.crc32(value)))
        section_info.append({"tag": tag.decode(), "offset": offset, "size": len(value),
                             "crc32": f"{zlib.crc32(value):08x}"})
        offset += len(value)
    for tag, value in sections:
        payload.extend(value)
    files["SpyVsSpy.dat"] = bytes(payload)
    stream_encode, stream_indices = stream_pair_tables()
    files["stream/pair-indices.bin"] = stream_indices[:16]
    files["stream/nes-dac.bin"] = bytes(dac(rgb) for rgb in NES_REFERENCE_RGB)
    files["stream/nes-color-map.json"] = (json.dumps({
        "calibration_source": "tools/nes_colors.py; tools/calibrate_nes_colors.py",
        "conversion": "nearest BBGGGRRR; all original NES palette codes retained",
        "colors": [{"nes_code": c, "reference_rgb": rgb, "uzebox_dac": dac(rgb)}
                   for c, rgb in enumerate(NES_REFERENCE_RGB)]
    }, indent=2)+"\n").encode()
    fg_encode, fg_indices = stream_foreground_tables()
    files["stream/foreground-pair-encode.bin"] = bytes(fg_encode[i] for i in range(256))
    files["stream/foreground-pair-indices.bin"] = fg_indices[:256]
    files["stream/attribute-cells.bin"] = b"".join(
        sum(symbol << (i*6) for i, symbol in enumerate(
            (56+(n & 3), 56+(n & 3), 56+(n >> 2), 56+(n >> 2)))).to_bytes(3, "little")
        for n in range(16))
    files["stream/packed-pair-encode.bin"] = bytes(
        stream_encode[(value & 3) | ((value >> 4) << 2)]
        if value & 0xcc == 0 else 255 for value in range(256))
    files["stream/config.inc"] = (
        "/* Generated from the source-ROM payload directory. */\n"
        f"#define SPY_STREAM_CHR_OFFSET {section_info[2]['offset']}\n").encode()
    files["stream/metadata.json"] = (json.dumps({
        "source_chr_bytes": len(rom.chr), "decoded_chr_offset": section_info[2]['offset'],
        "decoded_chr_tile_bytes": 32, "pair_indices": list(stream_indices),
        "foreground_colors": 16, "foreground_pair_indices": list(fg_indices),
        "foreground_wrap": "LUT+256 must equal color0; guard uses the encoded black/black pair",
        "framebuffer_stride": 65, "framebuffer_bytes": 15600,
        "cell_encoding": "four 6-bit symbols per three little-endian bytes",
        "ram_symbols": [0, 54], "background_palette_symbols": [56, 59],
        "scope": "Conversion tables only; no captured scene is a build input."
    }, indent=2)+"\n").encode()
    files["storage.inc"] = ("/* Generated from the original ROM payload. */\n"
                            f"#define SPY_PAYLOAD_BYTES {len(payload)}\n"
                            f"#define SPY_PAYLOAD_CRC32 0x{zlib.crc32(payload):08x}\n"
                            f"#define SPY_SOURCE_PRG_OFFSET {section_info[0]['offset']}\n"
                            "#define SPY_PAYLOAD_UZE_OFFSET 0xf200\n").encode()
    for path, value in files.items():
        write_if_changed(out / path, value)
    manifest = {"source_sha256": rom.digest, "mirroring": rom.mirroring,
                "prg_size": len(rom.prg), "chr_size": len(rom.chr), "vectors": rom.vectors,
                "chr_tiles": len(tiles), "palette": "original title palette codes decoded; atlas uses diagnostic grayscale",
                "dependency_offset_in_uze": 0xf200, "dependency_sections": section_info,
                "files": {path: {"size": len(value), "sha256": sha256(value).hexdigest()}
                          for path, value in files.items()}}
    manifest["metasprites"] = metasprite_metadata
    manifest["rooms"] = room_metadata
    manifest["world"] = world_metadata
    manifest["setup"] = setup_metadata
    manifest["menu"] = menu_metadata
    manifest["menu_screen"] = screen_metadata
    manifest["players"] = player_metadata
    manifest["mechanisms"] = mechanism_metadata
    manifest["transitions"] = transition_metadata
    manifest["status"] = status_metadata
    manifest["item_interactions"] = interaction_metadata
    manifest["combat"] = combat_metadata
    manifest["respawn"] = respawn_metadata
    manifest["actions"] = action_metadata
    manifest["time_expiry"] = expiry_metadata
    manifest["ai"] = ai_metadata
    manifest["ending"] = ending_metadata
    manifest["audio"] = audio_metadata
    manifest["title"] = {"background_commands": title["commands"], "sprites": len(title["oam"])//4,
                         "distinct_nes_colors": sorted(set(title["pixels"])), **title_metadata}
    write_if_changed(out / "manifest.json", json.dumps(manifest, indent=2) + "\n")
    print(f"Extracted {len(tiles)} lossless CHR tiles; payload {len(payload)} bytes; ROM {rom.digest}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--rom")
    args = p.parse_args()
    generate(Rom.read(args.rom or source_rom()))
