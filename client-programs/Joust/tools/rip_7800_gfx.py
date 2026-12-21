#!/usr/bin/env python3
"""
Joust 7800 -> Uzebox graphics ripper.

This tool is intentionally separate from gameplay. It emits indexed PNG tile
sheets aligned to 8x8 tiles, with each sheet capped at 16x16 tiles (128x128 px),
plus JSON/C manifests that the Uzebox asset-bank generator can consume later.

Important decode note:
Joust's MARIA object graphics are not ordinary linear 8x8 tiles. Sprite rows are
interleaved by page: a render object keeps a fixed low byte and uses descending
high bytes for successive rows. The earlier raw-page preview was useful for ROM
inspection, but it is not a recognizable graphics rip. The default ROM path now
uses the same pointer shape implied by AddSpriteToRenderList: fixed GFX low byte,
row high byte descending, and object width derived from the MARIA width nibble.
"""

from __future__ import annotations

import argparse
import binascii
import json
import re
import struct
import zlib
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

TILE_W = 8
TILE_H = 8
SHEET_TILES_W = 16
SHEET_TILES_H = 16
SHEET_W = TILE_W * SHEET_TILES_W
SHEET_H = TILE_H * SHEET_TILES_H
MAX_TILES_PER_SHEET = SHEET_TILES_W * SHEET_TILES_H
TRANSPARENT_INDEX = 0

# Logical RGB332 Uzebox-style indexed preview palette. PNG index values are
# preserved; colors are only for desktop inspection.
def build_uzebox_rgb332_palette() -> List[Tuple[int, int, int]]:
	palette: List[Tuple[int, int, int]] = []
	for i in range(256):
		r = ((i >> 5) & 0x07) * 255 // 7
		g = ((i >> 2) & 0x07) * 255 // 7
		b = (i & 0x03) * 255 // 3
		palette.append((r, g, b))
	return palette

@dataclass(frozen=True)
class RomImage:
	path: Path
	raw_size: int
	rom: bytes
	header_size: int
	mapping_base: int
	crc32: int
	header_kind: str

@dataclass(frozen=True)
class FrameSpec:
	name: str
	lo: int
	top_hi: int
	stop_hi: int
	palette_width: int
	palette_base: int
	bank: str
	note: str = ""

@dataclass(frozen=True)
class SheetSpec:
	name: str
	frames: Sequence[FrameSpec]
	bank: str
	note: str = ""

@dataclass(frozen=True)
class DecodeProfile:
	name: str
	note: str

DECODE_PROFILES: Sequence[DecodeProfile] = (
	DecodeProfile("pairs_msb", "pixels are bit pairs 76,54,32,10"),
	DecodeProfile("pairs_lsb", "pixels are bit pairs 67,45,23,01"),
	DecodeProfile("planes_hi_lo", "high plane in bits 7-4, low plane in bits 3-0"),
	DecodeProfile("planes_lo_hi", "low plane in bits 7-4, high plane in bits 3-0"),
)

DECODE_PROFILE_NAMES = tuple(profile.name for profile in DECODE_PROFILES)

# Tables from the render formulas in the disassembly.
BIRD_GFX_ANIMATION_OFFSET_LUT = [0x08, 0x14, 0x20, 0x20, 0x20]
BIRD_WALK_CYCLE_GFX_OFFSET_LUT = [0x00, 0x14, 0x28, 0x28, 0x28, 0x28, 0x28, 0x28, 0x28, 0x28]
BIRD_SPAWN_GFX_OFFSET_LUT = [0x82, 0x86, 0x8A, 0x8A, 0x8A, 0x8A, 0x8A, 0x8A, 0x8A, 0x8A]
PTERry_PALETTE_WIDTH = [0x9C, 0x9C, 0x9C, 0x1C, 0x1C, 0x1C]

# Low/high/palette-width entries copied from BackgroundSpriteGfx* LUTs. These are
# static scenery objects, not arbitrary page sweeps.
BACKGROUND_SPRITES: Sequence[Tuple[int, int, int, str]] = (
	(0xA4, 0xA8, 0x1A, "bg_00"), (0xFB, 0xA0, 0x1B, "bg_01"),
	(0xAA, 0xA8, 0x14, "bg_02"), (0xBA, 0xA8, 0x5C, "bg_03"),
	(0x97, 0xA8, 0x17, "bg_04"), (0xBA, 0xA8, 0x5C, "bg_05"),
	(0xA0, 0xA8, 0x1C, "bg_06"), (0x08, 0xC0, 0x17, "bg_07"),
	(0x11, 0xC0, 0x1A, "bg_08"), (0xBA, 0xA8, 0x5C, "bg_09"),
	(0x17, 0xC0, 0x17, "bg_10"), (0x00, 0xC0, 0x18, "bg_11"),
	(0x00, 0xC0, 0x18, "bg_12"), (0x8E, 0xA0, 0x05, "bg_13"),
	(0xBA, 0xA8, 0x5C, "bg_14"), (0x20, 0xC0, 0x3E, "bg_15"),
	(0x20, 0xC0, 0x3E, "bg_16"), (0x8E, 0xAF, 0x37, "bg_17"),
	(0x8E, 0xAF, 0x37, "bg_18"), (0xA9, 0xA0, 0x05, "bg_19"),
	(0xBE, 0xA8, 0x3F, "bg_20"), (0x3C, 0xC0, 0x3E, "bg_21"),
	(0x3C, 0xC0, 0x3E, "bg_22"), (0x8E, 0xAF, 0x37, "bg_23"),
	(0x8E, 0xAF, 0x37, "bg_24"), (0xC4, 0xA0, 0x06, "bg_25"),
	(0xC0, 0xA8, 0x3F, "bg_26"), (0xC2, 0xA8, 0x3F, "bg_27"),
	(0x8E, 0xAF, 0x37, "bg_28"), (0x8E, 0xAF, 0x37, "bg_29"),
	(0xDE, 0xA0, 0x03, "bg_30"), (0xC0, 0xA8, 0x3F, "bg_31"),
	(0xC2, 0xA8, 0x3F, "bg_32"),
)

def maria_width_bytes(palette_width: int) -> int:
	# MARIA stores width as a reverse 5-bit count. $1F means 1 byte, $1E means 2,
	# $1C means 4, etc. Clamp bad/character-mode values for diagnostic sheets.
	width = 32 - (palette_width & 0x1F)
	if width < 1:
		width = 1
	if width > 16:
		width = 16
	return width

def detect_mapping_base(rom_len: int) -> int:
	if rom_len <= 0x8000:
		return 0x10000 - rom_len
	if rom_len <= 0xC000:
		return 0x10000 - rom_len
	return 0x0000

def load_rom(path: Path) -> RomImage:
	data = path.read_bytes()
	header_size = 0
	header_kind = "raw"
	if len(data) > 128 and data[:16].startswith(b"ATARI7800"):
		header_size = 128
		header_kind = "a78"
	rom = data[header_size:]
	mapping_base = detect_mapping_base(len(rom))
	return RomImage(path, len(data), rom, header_size, mapping_base, binascii.crc32(rom) & 0xFFFFFFFF, header_kind)

def cpu_addr_to_offset(cpu_addr: int, rom: RomImage) -> Optional[int]:
	if cpu_addr < rom.mapping_base:
		return None
	off = cpu_addr - rom.mapping_base
	if off < 0 or off >= len(rom.rom):
		return None
	return off

def read_rom_byte(rom: RomImage, addr: int) -> int:
	off = cpu_addr_to_offset(addr, rom)
	if off is None:
		return 0
	return rom.rom[off]

def decode_pixel_byte(byte: int, profile: str = "pairs_msb", reverse_pixels: bool = False) -> List[int]:
	if profile == "pairs_msb":
		pixels = [(byte >> 6) & 0x03, (byte >> 4) & 0x03, (byte >> 2) & 0x03, byte & 0x03]
	elif profile == "pairs_lsb":
		pixels = [
			(((byte >> 6) & 0x01) << 1) | ((byte >> 7) & 0x01),
			(((byte >> 4) & 0x01) << 1) | ((byte >> 5) & 0x01),
			(((byte >> 2) & 0x01) << 1) | ((byte >> 3) & 0x01),
			((byte & 0x01) << 1) | ((byte >> 1) & 0x01),
		]
	elif profile == "planes_hi_lo":
		pixels = [(((byte >> (7 - i)) & 0x01) << 1) | ((byte >> (3 - i)) & 0x01) for i in range(4)]
	elif profile == "planes_lo_hi":
		pixels = [(((byte >> (3 - i)) & 0x01) << 1) | ((byte >> (7 - i)) & 0x01) for i in range(4)]
	else:
		raise ValueError(f"unknown decode profile: {profile}")
	if reverse_pixels:
		pixels.reverse()
	return pixels

def decode_maria_vertical_frame(spec: FrameSpec, rom: RomImage, reverse_pixels: bool = False, yflip: bool = False, decode_profile: str = "pairs_msb") -> List[List[int]]:
	width_bytes = maria_width_bytes(spec.palette_width)
	# Same slice count implied by AddSpriteToRenderList: render at top_hi, then
	# subtract 8 until the next slice would be below stop_hi.
	slices = ((spec.top_hi - spec.stop_hi) // 8) + 1 if spec.top_hi >= spec.stop_hi else 1
	height = max(8, slices * 8)
	rows: List[List[int]] = []
	for row_index in range(height):
		# A DL graphics pointer is the base; MARIA adds the zone OFFSET
		# (7..0 in an eight-line zone) before fetching a raster.
		hi = spec.top_hi + 7 - row_index
		row: List[int] = []
		for byte_index in range(width_bytes):
			addr = (hi << 8) | ((spec.lo + byte_index) & 0xFF)
			# The game's $47 DLL entries enable 16-line holey DMA: odd
			# 4 KiB blocks above $8000 are transparent, even if they hold code.
			value = 0 if addr >= 0x8000 and addr & 0x1000 else read_rom_byte(rom, addr)
			for pix in decode_pixel_byte(value, decode_profile, reverse_pixels):
				row.append(TRANSPARENT_INDEX if pix == 0 else ((spec.palette_base + pix) & 0xFF))
		rows.append(row)
	if yflip:
		rows.reverse()
	return rows

def make_placeholder_frame(spec: FrameSpec) -> List[List[int]]:
	width = maria_width_bytes(spec.palette_width) * 4
	slices = ((spec.top_hi - spec.stop_hi) // 8) + 1 if spec.top_hi >= spec.stop_hi else 1
	height = max(8, slices * 8)
	rows: List[List[int]] = []
	seed = sum(ord(c) for c in spec.name) & 0xFF
	for y in range(height):
		row: List[int] = []
		for x in range(width):
			border = x == 0 or y == 0 or x == width - 1 or y == height - 1
			if border:
				px = spec.palette_base + 3
			elif ((x ^ y ^ seed) & 3) == 0:
				px = TRANSPARENT_INDEX
			else:
				px = spec.palette_base + 1 + ((x + y + seed) & 1)
			row.append(px & 0xFF)
		rows.append(row)
	return rows

def blank_sheet() -> List[List[int]]:
	return [[TRANSPARENT_INDEX for _ in range(SHEET_W)] for _ in range(SHEET_H)]

def paste_frame_as_tiles(sheet: List[List[int]], frame: List[List[int]], tile_cursor: int) -> int:
	if not frame:
		return tile_cursor
	frame_h = len(frame)
	frame_w = len(frame[0])
	tiles_w = (frame_w + TILE_W - 1) // TILE_W
	tiles_h = (frame_h + TILE_H - 1) // TILE_H
	if tile_cursor + tiles_w * tiles_h > MAX_TILES_PER_SHEET:
		return tile_cursor
	for py in range(frame_h):
		for px in range(frame_w):
			# Store each frame as consecutive tiles, including its lower rows.
			# A rectangular paste with a linear cursor overlaps later frames.
			tile = tile_cursor + (py // TILE_H) * tiles_w + px // TILE_W
			dx = (tile % SHEET_TILES_W) * TILE_W + px % TILE_W
			dy = (tile // SHEET_TILES_W) * TILE_H + py % TILE_H
			if 0 <= dx < SHEET_W and 0 <= dy < SHEET_H:
				sheet[dy][dx] = frame[py][px] & 0xFF
	return tile_cursor + tiles_w * tiles_h

def write_indexed_png(path: Path, pixels: List[List[int]], palette: Sequence[Tuple[int, int, int]]) -> None:
	height = len(pixels)
	width = len(pixels[0]) if height else 0
	def chunk(tag: bytes, data: bytes) -> bytes:
		return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", binascii.crc32(tag + data) & 0xFFFFFFFF)
	palette_bytes = bytearray()
	for r, g, b in palette:
		palette_bytes.extend((r & 0xFF, g & 0xFF, b & 0xFF))
	raw = bytearray()
	for row in pixels:
		raw.append(0)
		raw.extend(px & 0xFF for px in row)
	png = bytearray(b"\x89PNG\r\n\x1a\n")
	png.extend(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 3, 0, 0, 0)))
	png.extend(chunk(b"PLTE", bytes(palette_bytes)))
	png.extend(chunk(b"tRNS", bytes([0] + [255] * 255)))
	png.extend(chunk(b"IDAT", zlib.compress(bytes(raw), 9)))
	png.extend(chunk(b"IEND", b""))
	path.write_bytes(bytes(png))

def make_frame_sheet(sheet_spec: SheetSpec, rom: Optional[RomImage], placeholder: bool, reverse_pixels: bool = False, yflip: bool = False, decode_profile: str = "pairs_msb") -> Tuple[List[List[int]], Dict[str, object]]:
	sheet = blank_sheet()
	tile_cursor = 0
	frames_meta: List[Dict[str, object]] = []
	for frame_index, frame_spec in enumerate(sheet_spec.frames):
		start_tile = tile_cursor
		if rom is not None and not placeholder:
			frame_pixels = decode_maria_vertical_frame(frame_spec, rom, reverse_pixels, yflip, decode_profile)
			source_status = "rom_maria_vertical_slices"
		else:
			frame_pixels = make_placeholder_frame(frame_spec)
			source_status = "placeholder"
		tile_cursor = paste_frame_as_tiles(sheet, frame_pixels, tile_cursor)
		frames_meta.append({
			"name": frame_spec.name,
			"index": frame_index,
			"start_tile": start_tile,
			"tile_count": tile_cursor - start_tile,
			"pixel_w": len(frame_pixels[0]) if frame_pixels else 0,
			"pixel_h": len(frame_pixels),
			"tiles_w": (len(frame_pixels[0]) + 7) // 8 if frame_pixels else 0,
			"tiles_h": (len(frame_pixels) + 7) // 8 if frame_pixels else 0,
			"gfx_lo": f"0x{frame_spec.lo:02X}",
			"top_hi": f"0x{frame_spec.top_hi:02X}",
			"stop_hi": f"0x{frame_spec.stop_hi:02X}",
			"source_cpu_addr_top": f"0x{((frame_spec.top_hi + 7) << 8) | frame_spec.lo:04X}",
			"zone_offset": 7,
			"holey_dma": 16,
			"palette_width": f"0x{frame_spec.palette_width:02X}",
			"width_bytes": maria_width_bytes(frame_spec.palette_width),
			"palette_base": frame_spec.palette_base,
			"source_status": source_status,
			"decode_profile": decode_profile,
			"reverse_pixels": reverse_pixels,
			"yflip": yflip,
			"note": frame_spec.note,
		})
	entry: Dict[str, object] = {
		"name": sheet_spec.name,
		"kind": "maria_vertical_frame_sheet",
		"png": f"{sheet_spec.name}.png",
		"tile_width": TILE_W,
		"tile_height": TILE_H,
		"sheet_tiles_w": SHEET_TILES_W,
		"sheet_tiles_h": SHEET_TILES_H,
		"tile_count": min(tile_cursor, MAX_TILES_PER_SHEET),
		"bank": sheet_spec.bank,
		"transparent_index": TRANSPARENT_INDEX,
		"decode": "maria_vertical_fixed_low_descending_hi_160a",
		"decode_profile": decode_profile,
		"reverse_pixels": reverse_pixels,
		"yflip": yflip,
		"note": sheet_spec.note,
		"frames": frames_meta,
	}
	return sheet, entry

def build_sheet_specs() -> List[SheetSpec]:
	sheets: List[SheetSpec] = []

	bird_frames: List[FrameSpec] = []
	# These pointer LUTs are indexed by object slot, not enemy palette/type.
	bird_types = [(2, "bounder", 0x24), (2, "hunter", 0x44), (2, "shadowlord", 0x64), (0, "player", 0x84), (1, "player1", 0x8C)]
	for type_index, type_name, pal in bird_types:
		for direction_name, base_lo in (("left", 0x00), ("right", 0x06)):
			for anim in range(3):
				lo = base_lo + (anim * 2) + BIRD_GFX_ANIMATION_OFFSET_LUT[type_index]
				bird_frames.append(FrameSpec(f"{type_name}_{direction_name}_air_{anim}", lo, 0xA8, 0x9C, 0x1E, pal, "actors"))
	sheets.append(SheetSpec("birds_airborne_frames", bird_frames, "actors", "Bird frames decoded from PrepareBirdSpriteForRenderList pointer math."))

	walk_frames: List[FrameSpec] = []
	for type_index, type_name, pal in bird_types:
		for direction_name, direction_add in (("left", 0x00), ("right", 0x0A)):
			for foot in range(5):
				lo = 0xC4 + direction_add + (foot * 2) + BIRD_WALK_CYCLE_GFX_OFFSET_LUT[type_index]
				walk_frames.append(FrameSpec(f"{type_name}_{direction_name}_walk_{foot}", lo & 0xFF, 0xAB, 0xA4, 0x1E, pal, "actors"))
	sheets.append(SheetSpec("birds_walk_frames", walk_frames, "actors", "On-platform bird frames decoded from RenderBirdOnPlatform pointer math."))

	spawn_frames: List[FrameSpec] = []
	for object_index, object_name, pal in ((0, "p0", 0x84), (1, "p1", 0x8C), (2, "enemy", 0x64)):
		for direction_name, add in (("left", 0x00), ("right", 0x02)):
			lo = BIRD_SPAWN_GFX_OFFSET_LUT[object_index] + add
			spawn_frames.append(FrameSpec(f"{object_name}_{direction_name}_spawn", lo & 0xFF, 0xA8, 0xA1, 0x1E, pal, "actors"))
	sheets.append(SheetSpec("birds_spawn_frames", spawn_frames, "actors", "Invulnerable spawn frames decoded from BirdSpawnGfxOffsetLUT."))

	rider_frames: List[FrameSpec] = []
	for direction_name, base_lo in (("left", 0x5C), ("right", 0x5E)):
		for rider_index, rider_name in enumerate(("p0", "p1", "bounder", "hunter", "shadowlord")):
			lo = base_lo + rider_index * 4
			rider_frames.append(FrameSpec(f"{rider_name}_{direction_name}_rider", lo & 0xFF, 0xA8, 0xA1, 0x7E, 0xA4, "riders_eggs"))
	# Hatched riders use C000 page data.
	for rider_index, rider_name in enumerate(("bounder", "hunter", "shadowlord")):
		rider_frames.append(FrameSpec(f"hatched_{rider_name}", 0x58 + rider_index * 2, 0xC0, 0xC0, 0x5E, 0xAC, "riders_eggs"))
	rider_frames.append(FrameSpec("rider_on_shell", 0xCB, 0xC0, 0xC0, 0x9E, 0xB4, "riders_eggs"))
	rider_frames.append(FrameSpec("broken_shell",0xCB,0xC0,0xC0,0x9E,0xC4,"riders_eggs"))
	sheets.append(SheetSpec("riders_frames", rider_frames, "riders_eggs", "Rider frames decoded from rider render paths."))

	flames = []
	for frame in range(14):
		flames.append(FrameSpec(f"flame_top_{frame}", 0x20+frame*2, 0xC0, 0xC0, 0x3E, 0xE4, "hud"))
		flames.append(FrameSpec(f"flame_bottom_{frame}", 0x3C+frame*2, 0xC0, 0xC0, 0x3E, 0xE4, "hud"))
	sheets.append(SheetSpec("flames_frames", flames, "hud", "Bridge flames addressed by the original flame animation LUTs."))

	egg_frames = [FrameSpec("egg_0", 0x80, 0xA8, 0xA4, 0x9F, 0xC4, "riders_eggs"), FrameSpec("egg_1", 0x81, 0xA8, 0xA4, 0x9F, 0xC4, "riders_eggs")]
	sheets.append(SheetSpec("eggs_frames", egg_frames, "riders_eggs", "Egg/wiggle frames from PrepareEggSpriteForRenderList."))

	pterry_frames: List[FrameSpec] = []
	for direction_name, base_lo in (("left", 0x2C), ("right", 0x44)):
		for anim in range(6):
			pterry_frames.append(FrameSpec(f"pterry_{direction_name}_{anim}", base_lo + anim * 4, 0xA8, 0x9A, PTERry_PALETTE_WIDTH[anim], 0xD4, "large_effects"))
	sheets.append(SheetSpec("pterry_frames", pterry_frames, "large_effects", "Pterry frames from PreparePterrySpriteForRenderList."))

	troll_frames = [FrameSpec(f"troll_{offset:02X}", offset, 0xA8, 0x9A, 0x1E, 0xE4, "large_effects") for offset in (0x00, 0x02, 0x04, 0x06)]
	sheets.append(SheetSpec("troll_frames", troll_frames, "large_effects", "Troll frames from TrollGfxOffset values."))

	effect_frames: List[FrameSpec] = []
	for frame in range(8):
		effect_frames.append(FrameSpec(f"explosion_{frame}", 0x70 + frame * 2, 0xA8, 0xA2, 0x7E, 0xF0, "large_effects"))
	for frame in range(8):
		effect_frames.append(FrameSpec(f"dissolve_{frame}", 0x78 + frame * 4, 0xA8, 0xA1, 0x1C, 0xF4, "large_effects"))
	sheets.append(SheetSpec("effects_frames", effect_frames, "large_effects", "Explosion and platform dissolve particle frames."))

	background_frames = [FrameSpec(name, lo, hi, max(0x80, hi - 7), pw, 0x34 + ((i % 6) * 4), "background") for i, (lo, hi, pw, name) in enumerate(BACKGROUND_SPRITES)]
	sheets.append(SheetSpec("background_objects", background_frames, "background", "Static background sprites from BackgroundSpriteGfxLo/Hi/PaletteWidth LUTs."))

	sheets.append(SheetSpec("lava_sparkle_frames",[FrameSpec(f"sparkle_{i}",0xBE+i,0xA8,0xA8,0x3F,0xE4,"hud") for i in range(6)],"hud","Visible lava sparkle rasters."))
	return sheets

def make_decode_diagnostic(rom: Optional[RomImage], placeholder: bool) -> Tuple[List[List[int]], Dict[str, object]]:
	# A small sheet that shows the same sample frames using alternate pixel bit
	# profiles and X/Y orientation. This is for validating assumptions when a
	# frame appears mirrored, upside-down, or color-bit-swapped.
	samples = [
		FrameSpec("bird_left_sample", 0x00 + BIRD_GFX_ANIMATION_OFFSET_LUT[0], 0xA8, 0x9C, 0x1E, 0x24, "diag"),
		FrameSpec("pterry_left_sample", 0x2C, 0xA8, 0x9A, 0x1C, 0xD4, "diag"),
		FrameSpec("rider_left_sample", 0x5C, 0xA8, 0xA1, 0x7E, 0xA4, "diag"),
		FrameSpec("egg_sample", 0x80, 0xA8, 0xA4, 0x9F, 0xC4, "diag"),
	]
	sheet = blank_sheet()
	tile_cursor = 0
	meta: List[Dict[str, object]] = []
	for sample in samples:
		for profile in DECODE_PROFILE_NAMES:
			for suffix, rev, yflip in (("normal", False, False), ("xrev", True, False), ("yflip", False, True), ("xyflip", True, True)):
				frame_name = f"{sample.name}_{profile}_{suffix}"
				frame_spec = FrameSpec(frame_name, sample.lo, sample.top_hi, sample.stop_hi, sample.palette_width, sample.palette_base, "diag")
				if rom is not None and not placeholder:
					pixels = decode_maria_vertical_frame(frame_spec, rom, rev, yflip, profile)
				else:
					pixels = make_placeholder_frame(frame_spec)
				start_tile = tile_cursor
				tile_cursor = paste_frame_as_tiles(sheet, pixels, tile_cursor)
				meta.append({"name": frame_name, "start_tile": start_tile, "tile_count": tile_cursor - start_tile, "decode_profile": profile, "reverse_pixels": rev, "yflip": yflip})
	entry: Dict[str, object] = {
		"name": "decode_diagnostics",
		"kind": "diagnostic_maria_decode_modes",
		"png": "decode_diagnostics.png",
		"tile_count": min(tile_cursor, MAX_TILES_PER_SHEET),
		"bank": "diagnostic",
		"decode": "maria_vertical_fixed_low_descending_hi_profile_variants",
		"frames": meta,
		"note": "For each sample/profile: normal, X-reversed, Y-flipped, XY-flipped. If this sheet overflows, use debug_contacts/decode_profiles_contact_xN.png.",
	}
	return sheet, entry

def scale_pixels(pixels: List[List[int]], scale: int) -> List[List[int]]:
	if scale <= 1:
		return [row[:] for row in pixels]
	out: List[List[int]] = []
	for row in pixels:
		scaled_row: List[int] = []
		for px in row:
			scaled_row.extend([px] * scale)
		for _ in range(scale):
			out.append(scaled_row[:])
	return out

def write_debug_scaled_png(path: Path, pixels: List[List[int]], palette: Sequence[Tuple[int, int, int]], scale: int) -> None:
	if scale <= 1:
		return
	path.parent.mkdir(parents=True, exist_ok=True)
	write_indexed_png(path, scale_pixels(pixels, scale), palette)

def decode_frame_for_contact(frame_spec: FrameSpec, rom: Optional[RomImage], placeholder: bool, reverse_pixels: bool, yflip: bool, decode_profile: str) -> List[List[int]]:
	if rom is not None and not placeholder:
		return decode_maria_vertical_frame(frame_spec, rom, reverse_pixels, yflip, decode_profile)
	return make_placeholder_frame(frame_spec)

def write_sheet_contact(path: Path, sheet_spec: SheetSpec, rom: Optional[RomImage], placeholder: bool, palette: Sequence[Tuple[int, int, int]], scale: int, reverse_pixels: bool, yflip: bool, decode_profile: str) -> None:
	if scale <= 1 or not sheet_spec.frames:
		return
	frames = [decode_frame_for_contact(frame_spec, rom, placeholder, reverse_pixels, yflip, decode_profile) for frame_spec in sheet_spec.frames]
	max_w = max((len(frame[0]) if frame else 1) for frame in frames)
	max_h = max((len(frame) if frame else 1) for frame in frames)
	columns = 8
	pad = 2
	cell_w = (max_w + pad * 2) * scale
	cell_h = (max_h + pad * 2) * scale
	rows = (len(frames) + columns - 1) // columns
	canvas = [[TRANSPARENT_INDEX for _ in range(columns * cell_w)] for _ in range(rows * cell_h)]
	for index, frame in enumerate(frames):
		col = index % columns
		row = index // columns
		base_x = col * cell_w + pad * scale
		base_y = row * cell_h + pad * scale
		for y, src_row in enumerate(frame):
			for x, px in enumerate(src_row):
				for sy in range(scale):
					for sx in range(scale):
						canvas[base_y + y * scale + sy][base_x + x * scale + sx] = px & 0xFF
	path.parent.mkdir(parents=True, exist_ok=True)
	write_indexed_png(path, canvas, palette)

def write_decode_profile_legend(path: Path) -> None:
	lines = [
		"decode_profiles_contact layout",
		"==============================",
		"Rows: bird, pterry, rider, egg",
		"Columns repeat this 16-column block:",
	]
	col = 0
	for profile in DECODE_PROFILE_NAMES:
		for suffix, rev, yflip in (("normal", False, False), ("xrev", True, False), ("yflip", False, True), ("xyflip", True, True)):
			lines.append(f"  column {col:02d}: profile={profile} orientation={suffix} reverse_pixels={int(rev)} yflip={int(yflip)}")
			col += 1
	lines.append("")
	lines.append("Default source-sheet profile is pairs_msb/normal. Change with:")
	lines.append("  make rip-gfx GFX_DECODE_PROFILE=pairs_msb GFX_RIP_FLAGS='--reverse-pixels'")
	lines.append("")
	path.parent.mkdir(parents=True, exist_ok=True)
	path.write_text("\n".join(lines), encoding="utf-8")

def write_decode_profile_contact(path: Path, rom: Optional[RomImage], placeholder: bool, palette: Sequence[Tuple[int, int, int]], scale: int) -> None:
	if scale <= 1:
		return
	samples = [
		FrameSpec("bird_left_sample", 0x00 + BIRD_GFX_ANIMATION_OFFSET_LUT[0], 0xA8, 0x9C, 0x1E, 0x24, "diag"),
		FrameSpec("pterry_left_sample", 0x2C, 0xA8, 0x9A, 0x1C, 0xD4, "diag"),
		FrameSpec("rider_left_sample", 0x5C, 0xA8, 0xA1, 0x7E, 0xA4, "diag"),
		FrameSpec("egg_sample", 0x80, 0xA8, 0xA4, 0x9F, 0xC4, "diag"),
	]
	variants = []
	for profile in DECODE_PROFILE_NAMES:
		for suffix, rev, yflip in (("n", False, False), ("x", True, False), ("y", False, True), ("xy", True, True)):
			variants.append((profile, suffix, rev, yflip))
	frames: List[List[List[int]]] = []
	for sample in samples:
		for profile, _suffix, rev, yflip in variants:
			frames.append(decode_frame_for_contact(sample, rom, placeholder, rev, yflip, profile))
	max_w = max((len(frame[0]) if frame else 1) for frame in frames)
	max_h = max((len(frame) if frame else 1) for frame in frames)
	pad = 2
	columns = len(variants)
	rows = len(samples)
	cell_w = (max_w + pad * 2) * scale
	cell_h = (max_h + pad * 2) * scale
	canvas = [[TRANSPARENT_INDEX for _ in range(columns * cell_w)] for _ in range(rows * cell_h)]
	idx = 0
	for row in range(rows):
		for col in range(columns):
			frame = frames[idx]
			idx += 1
			base_x = col * cell_w + pad * scale
			base_y = row * cell_h + pad * scale
			for y, src_row in enumerate(frame):
				for x, px in enumerate(src_row):
					for sy in range(scale):
						for sx in range(scale):
							canvas[base_y + y * scale + sy][base_x + x * scale + sx] = px & 0xFF
	path.parent.mkdir(parents=True, exist_ok=True)
	write_indexed_png(path, canvas, palette)

def write_c_manifest(path: Path, manifest: Dict[str, object]) -> None:
	lines: List[str] = []
	lines.append("#ifndef JOUST_RIPPED_GFX_MANIFEST_H")
	lines.append("#define JOUST_RIPPED_GFX_MANIFEST_H")
	lines.append("")
	lines.append("/* Generated by tools/rip_7800_gfx.py. Tile indexes refer to 8x8")
	lines.append(" * cells in each 16x16-tile PNG sheet. */")
	lines.append("")
	rom = manifest.get("rom_info")
	if isinstance(rom, dict):
		lines.append(f"#define JOUST_GFX_ROM_SIZE {int(rom['rom_size'])}u")
		lines.append(f"#define JOUST_GFX_ROM_MAPPING_BASE 0x{int(rom['mapping_base']):04X}u")
		lines.append(f"#define JOUST_GFX_ROM_CRC32 0x{int(rom['crc32']):08X}u")
		lines.append("")
	for sheet in manifest["sheets"]:  # type: ignore[index]
		name = str(sheet["name"]).upper()
		prefix = re.sub(r"[^A-Z0-9]+", "_", name)
		lines.append(f"#define JOUST_GFX_SHEET_{prefix}_TILE_COUNT {int(sheet['tile_count'])}u")
		if "frames" in sheet:
			for frame in sheet["frames"]:  # type: ignore[index]
				frame_name = re.sub(r"[^A-Z0-9]+", "_", str(frame["name"]).upper())
				lines.append(f"#define JOUST_GFX_TILE_{prefix}_{frame_name} {int(frame['start_tile'])}u")
		lines.append("")
	lines.append("#endif")
	lines.append("")
	path.write_text("\n".join(lines), encoding="utf-8")

def write_asm_reference(path: Path, asm_path: Optional[Path]) -> None:
	if asm_path is None:
		path.write_text("No --asm file supplied.\n", encoding="utf-8")
		return
	text = asm_path.read_text(encoding="utf-8", errors="replace")
	interesting: List[str] = []
	for lineno, line in enumerate(text.splitlines(), 1):
		if any(token in line for token in (
			"PrepareBirdSpriteForRenderList",
			"PreparePterrySpriteForRenderList",
			"PrepareEggSpriteForRenderList",
			"PrepareTrollSpriteForRenderList",
			"PrepareRiderOnBirdSpriteForRenderList",
			"AddSpriteToRenderList",
			"BirdWalkCycleGfxOffsetLUT",
			"BirdSpawnGfxOffsetLUT",
			"BirdGfxAnimationOffsetLUT",
			"PterrySpritePaletteAndWidthLUT",
			"BackgroundSpriteGfxLoLUT",
			"BackgroundSpriteGfxHiLUT",
			"BackgroundSpritePaletteWidthLUT",
			"SpriteGFX2",
			"ORG $A000",
			"ORG $C000",
		)):
			interesting.append(f"{lineno}: {line}")
	path.write_text("\n".join(interesting) + "\n", encoding="utf-8")

def main(argv: Optional[Sequence[str]] = None) -> int:
	parser = argparse.ArgumentParser(description="Rip Joust 7800 MARIA graphics as Uzebox-indexed 8x8 PNG sheets.")
	parser.add_argument("--rom", type=Path, help="Joust 7800 .a78 or raw ROM binary")
	parser.add_argument("--asm", type=Path, help="Joust 7800 disassembly text for pointer-reference report")
	parser.add_argument("--out", type=Path, default=Path("assets_png"), help="output directory")
	parser.add_argument("--placeholder", action="store_true", help="force placeholder sheets even if --rom is supplied")
	parser.add_argument("--strict-rom", action="store_true", help="fail if --rom is not supplied")
	parser.add_argument("--decode-profile", choices=DECODE_PROFILE_NAMES, default="pairs_msb", help="MARIA byte-to-pixel decode profile for source sheets")
	parser.add_argument("--reverse-pixels", action="store_true", help="reverse pixel order inside each graphics byte")
	parser.add_argument("--yflip", action="store_true", help="flip extracted frames vertically")
	parser.add_argument("--debug-scale", type=int, default=4, help="also emit nearest-neighbor scaled inspection PNGs under debug_scaled; 0 disables")
	parser.add_argument("--contact-scale", type=int, default=8, help="emit cropped frame contact sheets under debug_contacts; 0 disables")
	args = parser.parse_args(argv)

	if args.strict_rom and args.rom is None:
		parser.error("--strict-rom requires --rom")

	rom: Optional[RomImage] = None
	if args.rom is not None:
		rom = load_rom(args.rom)

	args.out.mkdir(parents=True, exist_ok=True)
	palette = build_uzebox_rgb332_palette()
	manifest: Dict[str, object] = {
		"format": "joust7800_uzebox_gfx_manifest_v4",
		"frame_tile_layout": "consecutive_row_major_tiles",
		"tile_width": TILE_W,
		"tile_height": TILE_H,
		"sheet_tiles_w": SHEET_TILES_W,
		"sheet_tiles_h": SHEET_TILES_H,
		"sheet_width_pixels": SHEET_W,
		"sheet_height_pixels": SHEET_H,
		"palette": "rgb332_indexed_uzebox_logical",
		"transparent_index": TRANSPARENT_INDEX,
		"decode": "maria_vertical_fixed_low_descending_hi_160a",
		"decode_profile": args.decode_profile,
		"decode_profiles_available": [{"name": profile.name, "note": profile.note} for profile in DECODE_PROFILES],
		"reverse_pixels": args.reverse_pixels,
		"yflip": args.yflip,
		"rom": None if args.rom is None else str(args.rom),
		"asm": None if args.asm is None else str(args.asm),
		"rom_info": None if rom is None else {
			"raw_size": rom.raw_size,
			"rom_size": len(rom.rom),
			"header_size": rom.header_size,
			"header_kind": rom.header_kind,
			"mapping_base": rom.mapping_base,
			"crc32": rom.crc32,
		},
		"sheets": [],
		"debug_scaled_preview": None if args.debug_scale <= 1 else {"directory": "debug_scaled", "scale": args.debug_scale, "note": "inspection only; do not import as source tiles"},
		"debug_contact_preview": None if args.contact_scale <= 1 else {"directory": "debug_contacts", "scale": args.contact_scale, "note": "cropped inspection only; do not import as source tiles"},
	}

	for sheet_spec in build_sheet_specs():
		sheet_pixels, entry = make_frame_sheet(sheet_spec, rom, args.placeholder, args.reverse_pixels, args.yflip, args.decode_profile)
		write_indexed_png(args.out / f"{sheet_spec.name}.png", sheet_pixels, palette)
		write_debug_scaled_png(args.out / "debug_scaled" / f"{sheet_spec.name}_x{args.debug_scale}.png", sheet_pixels, palette, args.debug_scale)
		write_sheet_contact(args.out / "debug_contacts" / f"{sheet_spec.name}_contact_x{args.contact_scale}.png", sheet_spec, rom, args.placeholder, palette, args.contact_scale, args.reverse_pixels, args.yflip, args.decode_profile)
		manifest["sheets"].append(entry)  # type: ignore[index]

	diag_pixels, diag_entry = make_decode_diagnostic(rom, args.placeholder)
	write_indexed_png(args.out / "decode_diagnostics.png", diag_pixels, palette)
	write_debug_scaled_png(args.out / "debug_scaled" / f"decode_diagnostics_x{args.debug_scale}.png", diag_pixels, palette, args.debug_scale)
	write_decode_profile_contact(args.out / "debug_contacts" / f"decode_profiles_contact_x{args.contact_scale}.png", rom, args.placeholder, palette, args.contact_scale)
	write_decode_profile_legend(args.out / "debug_contacts" / "decode_profiles_legend.txt")
	manifest["sheets"].append(diag_entry)  # type: ignore[index]

	(args.out / "joust_gfx_manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
	write_c_manifest(args.out / "joust_gfx_manifest.h", manifest)
	write_asm_reference(args.out / "joust_gfx_asm_reference.txt", args.asm)

	print(f"wrote {len(manifest['sheets'])} indexed PNG sheets to {args.out}")
	if args.debug_scale > 1:
		print(f"wrote scaled inspection PNGs to {args.out / 'debug_scaled'}")
	if args.contact_scale > 1:
		print(f"wrote cropped contact PNGs to {args.out / 'debug_contacts'}")
	if rom is None:
		print("note: no ROM supplied; sheets are deterministic placeholders")
	elif args.placeholder:
		print("note: --placeholder supplied; ROM was not decoded")
	else:
		print(f"note: ROM size={len(rom.rom)} mapping_base=0x{rom.mapping_base:04X} crc32=0x{rom.crc32:08X}")
		print(f"note: decoded with MARIA fixed-low/descending-high sprite slicing, profile={args.decode_profile}")
		print("note: inspect debug_contacts/decode_profiles_contact_xN.png before changing profile/orientation")
	return 0

if __name__ == "__main__":
	raise SystemExit(main())
