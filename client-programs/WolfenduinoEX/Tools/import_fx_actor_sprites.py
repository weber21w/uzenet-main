#!/usr/bin/env python3
"""
Import WolfenduinoFX one-byte-per-pixel actor sprite blobs into this port's
packed 2bpp PROGMEM header format.

Expected source files:
	WolfenduinoFX-master/Wolf/Generated/Data_Guard.h/.bin
	WolfenduinoFX-master/Wolf/Generated/Data_Dog.h/.bin
	WolfenduinoFX-master/Wolf/Generated/Data_SS.h/.bin
	WolfenduinoFX-master/Wolf/Generated/Data_Boss.h/.bin
"""
import argparse
import pathlib
import re

FILES = ["Data_Guard.h", "Data_Dog.h", "Data_SS.h", "Data_Boss.h"]


def parse_frames(text):
	return [tuple(map(int, m)) for m in re.findall(r"\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\s*\}", text)]


def pack_2bpp(values):
	out = []
	for i in range(0, len(values), 4):
		b = 0
		for j, v in enumerate(values[i:i + 4]):
			b |= (v & 3) << (j * 2)
		out.append(b)
	return out


def format_values(values):
	out = []
	for i, v in enumerate(values):
		if i % 16 == 0:
			out.append("\t")
		out.append(f"0x{v:02x}")
		if i != len(values) - 1:
			out.append(",")
		if i % 16 == 15:
			out.append("\n")
	if len(values) % 16:
		out.append("\n")
	return "".join(out)


def import_file(src_dir, dst_dir, filename):
	src_header = (src_dir / filename).read_text()
	frames = parse_frames(src_header)
	raw = (src_dir / filename.replace(".h", ".bin")).read_bytes()

	if any(v > 3 for v in raw):
		raise ValueError(f"{filename}: source contains non-2bpp palette values")

	dst_path = dst_dir / filename
	old = dst_path.read_text()
	guard = re.search(r"#ifndef\s+([A-Za-z0-9_]+)", old).group(1)
	frames_name = re.search(r"const\s+SpriteFrame\s+([A-Za-z0-9_]+)\[\]", old).group(1)
	array_name = re.search(r"const\s+uint8_t\s+([A-Za-z0-9_]+)\[\]", old).group(1)

	packed = pack_2bpp(raw)
	body = []
	body.append(f"#ifndef {guard}\n#define {guard}\n\n#include \"SpriteFrame.h\"\n\n")
	body.append(f"const SpriteFrame {frames_name}[] PROGMEM = {{\n")
	for offset, width, height, xoffset in frames:
		body.append(f"\t{{ {offset}, {width}, {height}, {xoffset} }},\n")
	body.append("};\n\n")
	body.append(f"const uint8_t {array_name}[] PROGMEM = {{\n")
	body.append(format_values(packed))
	body.append("};\n\n#endif\n")
	dst_path.write_text("".join(body))
	print(f"{filename}: raw={len(raw)} packed={len(packed)} frames={len(frames)}")


def main():
	parser = argparse.ArgumentParser()
	parser.add_argument("fx_generated_dir", type=pathlib.Path)
	parser.add_argument("dataheaders_dir", type=pathlib.Path)
	args = parser.parse_args()
	for filename in FILES:
		import_file(args.fx_generated_dir, args.dataheaders_dir, filename)


if __name__ == "__main__":
	main()
