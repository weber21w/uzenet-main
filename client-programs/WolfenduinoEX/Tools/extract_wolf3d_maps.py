#!/usr/bin/env python3
"""
Extract Wolfenstein 3D map planes into the WolfenduinoFX raw-map format.

Input:
	MAPHEAD.WL6 / GAMEMAPS.WL6, or equivalent extension pair.

Output:
	RawMaps/rawmapNN.dat files. Each file is 8192 bytes:
		64x64 plane 0 low bytes, followed by 64x64 plane 1 low bytes.

Use only with game data you are legally allowed to use.
"""
import argparse
import os
import struct
from pathlib import Path

MAP_HEADER_SIZE = 38
MAP_SIZE = 64
PLANE_WORDS = MAP_SIZE * MAP_SIZE

NEARTAG = 0xa7
FARTAG = 0xa8


def read_u16(data, off):
	return struct.unpack_from('<H', data, off)[0]


def read_u32(data, off):
	return struct.unpack_from('<I', data, off)[0]


def load_map_offsets(maphead):
	data = Path(maphead).read_bytes()
	if len(data) < 6:
		raise SystemExit(f"{maphead}: too small")
	rlew_tag = read_u16(data, 0)
	offsets = []
	for off in range(2, len(data) - 3, 4):
		value = read_u32(data, off)
		if value not in (0, 0xffffffff):
			offsets.append(value)
	return rlew_tag, offsets


def parse_map_header(gamemaps, header_offset):
	if header_offset + MAP_HEADER_SIZE > len(gamemaps):
		return None
	plane_starts = [read_u32(gamemaps, header_offset + i * 4) for i in range(3)]
	plane_lengths = [read_u16(gamemaps, header_offset + 12 + i * 2) for i in range(3)]
	width = read_u16(gamemaps, header_offset + 18)
	height = read_u16(gamemaps, header_offset + 20)
	name_raw = gamemaps[header_offset + 22:header_offset + 38]
	name = name_raw.split(b'\0', 1)[0].decode('ascii', errors='replace')
	return plane_starts, plane_lengths, width, height, name


def carmack_expand(src, expanded_bytes):
	out = []
	pos = 0
	target_words = expanded_bytes // 2

	while len(out) < target_words:
		if pos + 2 > len(src):
			raise ValueError("Carmack stream ended early")
		word = read_u16(src, pos)
		pos += 2
		tag = word >> 8
		count = word & 0xff

		if tag == NEARTAG:
			if count == 0:
				if pos >= len(src):
					raise ValueError("Carmack near escape ended early")
				out.append((word & 0xff00) | src[pos])
				pos += 1
			else:
				if pos >= len(src):
					raise ValueError("Carmack near offset ended early")
				offset = src[pos]
				pos += 1
				copy_from = len(out) - offset
				if copy_from < 0:
					raise ValueError("invalid Carmack near offset")
				for _ in range(count):
					out.append(out[copy_from])
					copy_from += 1
		elif tag == FARTAG:
			if count == 0:
				if pos >= len(src):
					raise ValueError("Carmack far escape ended early")
				out.append((word & 0xff00) | src[pos])
				pos += 1
			else:
				if pos + 2 > len(src):
					raise ValueError("Carmack far offset ended early")
				offset = read_u16(src, pos)
				pos += 2
				copy_from = offset
				if copy_from >= len(out):
					raise ValueError("invalid Carmack far offset")
				for _ in range(count):
					out.append(out[copy_from])
					copy_from += 1
		else:
			out.append(word)

	return out[:target_words]


def rlew_expand(words, rlew_tag, expanded_words):
	out = []
	pos = 0
	while len(out) < expanded_words:
		if pos >= len(words):
			raise ValueError("RLEW stream ended early")
		value = words[pos]
		pos += 1
		if value == rlew_tag:
			if pos + 2 > len(words):
				raise ValueError("RLEW run ended early")
			count = words[pos]
			run_value = words[pos + 1]
			pos += 2
			out.extend([run_value] * count)
		else:
			out.append(value)
	return out[:expanded_words]


def decode_plane(gamemaps, start, length, rlew_tag):
	if start == 0 or length == 0:
		return [0] * PLANE_WORDS
	compressed = gamemaps[start:start + length]
	if len(compressed) < 2:
		raise ValueError("plane stream missing Carmack expanded length")
	# Wolf3D stores the Carmack-expanded byte length as a little-endian word
	# before the actual Carmack stream.  Do not feed this length word to the
	# Carmack decoder; it is metadata, not a compressed data word.
	expanded_bytes = read_u16(compressed, 0)
	carmack_words = carmack_expand(compressed[2:], expanded_bytes)
	if not carmack_words:
		raise ValueError("empty Carmack output")
	return rlew_expand(carmack_words, rlew_tag, PLANE_WORDS)


def write_raw_map(path, plane0, plane1):
	out = bytearray()
	out.extend((w & 0xff) for w in plane0)
	out.extend((w & 0xff) for w in plane1)
	Path(path).write_bytes(out)


def apply_preset(args):
	if args.preset in (None, "custom"):
		return
	if args.preset == "shareware":
		if args.count == 0:
			args.count = 10
		return
	if args.preset in ("wl6-full", "registered", "full"):
		if args.count == 0:
			args.count = 60
		return
	raise SystemExit(f"unknown preset: {args.preset}")


def clear_rawmap_outputs(out_dir, prefix):
	for pattern in (f"{prefix}*.dat", f"{prefix}*.raw"):
		for path in out_dir.glob(pattern):
			if path.is_file():
				path.unlink()


def main():
	parser = argparse.ArgumentParser(description="Extract Wolf3D GAMEMAPS/MAPHEAD into WolfenduinoFX rawmap files")
	parser.add_argument("--preset", choices=("custom", "shareware", "wl6-full", "registered", "full"), default="custom", help="Extraction preset. wl6-full/registered/full exports up to 60 maps by default.")
	parser.add_argument("--maphead", required=True, help="Path to MAPHEAD.WL6/.WL1/etc")
	parser.add_argument("--gamemaps", required=True, help="Path to GAMEMAPS.WL6/.WL1/etc")
	parser.add_argument("--out-dir", default="../Assets/RawMaps", help="Output RawMaps directory")
	parser.add_argument("--first", type=int, default=0, help="First decoded map index to export")
	parser.add_argument("--count", type=int, default=0, help="Number of maps to export. 0 means all valid maps after --first unless a preset sets a default")
	parser.add_argument("--prefix", default="rawmap", help="Output filename prefix")
	parser.add_argument("--clear-out-dir", action="store_true", help="Delete existing rawmap*.dat/rawmap*.raw files in the output directory before extraction")
	args = parser.parse_args()
	apply_preset(args)

	rlew_tag, offsets = load_map_offsets(args.maphead)
	gamemaps = Path(args.gamemaps).read_bytes()
	out_dir = Path(args.out_dir)
	out_dir.mkdir(parents=True, exist_ok=True)
	if args.clear_out_dir:
		clear_rawmap_outputs(out_dir, args.prefix)

	end = len(offsets) if args.count == 0 else min(len(offsets), args.first + args.count)
	exported = 0
	for src_index in range(args.first, end):
		header = parse_map_header(gamemaps, offsets[src_index])
		if header is None:
			continue
		plane_starts, plane_lengths, width, height, name = header
		if width != MAP_SIZE or height != MAP_SIZE:
			print(f"skipping map {src_index}: unsupported size {width}x{height} {name}")
			continue
		try:
			plane0 = decode_plane(gamemaps, plane_starts[0], plane_lengths[0], rlew_tag)
			plane1 = decode_plane(gamemaps, plane_starts[1], plane_lengths[1], rlew_tag)
		except ValueError as exc:
			raise SystemExit(f"map {src_index} {name}: {exc}") from exc
		out_path = out_dir / f"{args.prefix}{exported:02d}.dat"
		write_raw_map(out_path, plane0, plane1)
		print(f"wrote {out_path} from map {src_index}: {name}")
		exported += 1

	print(f"exported {exported} raw maps")


if __name__ == "__main__":
	main()
