#!/usr/bin/env python3
import json
import argparse
import os
import re
import struct
from pathlib import Path

MAGIC = 0x4b503357	# "W3PK" little endian
VERSION = 4
HEADER_SIZE = 16
ENTRY_SIZE = 16
ALIGN = 512
MAP_SIZE = 64
RAW_LEVEL_SIZE = MAP_SIZE * MAP_SIZE * 2
PAK_LEVEL_SIZE = MAP_SIZE * MAP_SIZE * 4
AREATILE = 107

WRES_TYPE_LEVEL = 1
WRES_TYPE_GUI = 2
WRES_TYPE_MUSIC = 3
WRES_TYPE_SPRITE = 4
WRES_TYPE_SFX = 5
WRES_FLAG_NONE = 0
WRES_LEVEL_BASE = 0x0000
WRES_MUSIC_BASE = 0x0100
WRES_SPRITE_COMMON = 0x0350
WRES_SPRITE_BOSS_BASE = 0x0300
WRES_SPRITE_PLAYER_BASE = 0x0310
WRES_SPRITE_WEAPON_BASE = 0x0320
WRES_SPRITE_ENEMY_BASE = 0x0330
WRES_SPRITE_ENEMY_OFFICER = WRES_SPRITE_ENEMY_BASE + 0
WRES_SPRITE_ENEMY_MUTANT = WRES_SPRITE_ENEMY_BASE + 1
WRES_AUDIO_SFX = 0x0340
DISPLAYWIDTH = 128
DISPLAYHEIGHT = 64
WEAPON_FRAME_COUNT = 4


GUI_RESOURCES = [
	("Data_TitleBG.bin", 0x0200),
	("Data_HelpBG.bin", 0x0201),
	("Data_WinBG.bin", 0x0202),
	("Data_FloorCompleteBG.bin", 0x0203),
	("Data_FloorCompleteBG1.bin", 0x0204),
	("Data_FloorCompleteBG2.bin", 0x0205),
	("Data_UI.bin", 0x0210),
	("Data_Faces.bin", 0x0211),
]


PATCH_SYMBOLS = {
	"PC_ENV_SPEED": 0,
	"PC_NOISE_PARAMS": 1,
	"PC_WAVE": 2,
	"PC_NOTE_UP": 3,
	"PC_NOTE_DOWN": 4,
	"PC_NOTE_CUT": 5,
	"PC_NOTE_HOLD": 6,
	"PC_ENV_VOL": 7,
	"PC_PITCH": 8,
	"PC_TREMOLO_LEVEL": 9,
	"PC_TREMOLO_RATE": 10,
	"PC_SLIDE": 11,
	"PC_SLIDE_SPEED": 12,
	"PC_LOOP_START": 13,
	"PC_LOOP_END": 14,
	"PATCH_END": 0xff,
}


def natural_key(path):
	text = Path(path).name.lower()
	return [int(tok) if tok.isdigit() else tok for tok in re.split(r"(\d+)", text)]


def align_up(value, alignment):
	return (value + alignment - 1) & ~(alignment - 1)


def add_entry(entries, res_id, res_type, data):
	entries.append({
		"id": res_id,
		"type": res_type,
		"flags": WRES_FLAG_NONE,
		"data": data,
		"offset": 0,
	})


def parse_tile_enum(tile_header):
	text = Path(tile_header).read_text()
	match = re.search(r"enum\s+TileType\s*\{(.*?)\};", text, re.S)
	if not match:
		raise SystemExit(f"could not find enum TileType in {tile_header}")

	body = re.sub(r"/\*.*?\*/", "", match.group(1), flags=re.S)
	body = re.sub(r"//.*", "", body)
	values = {}
	current = -1

	for raw_entry in body.split(','):
		entry = raw_entry.strip()
		if not entry:
			continue
		if '=' in entry:
			name, expr = [part.strip() for part in entry.split('=', 1)]
			expr = expr.replace('(', '').replace(')', '')
			if expr in values:
				current = values[expr]
			else:
				try:
					current = int(expr, 0)
				except ValueError as exc:
					raise SystemExit(f"unsupported enum expression in {tile_header}: {entry}") from exc
		else:
			name = entry
			current += 1
		values[name] = current

	return values


class RawMapConverter:
	def __init__(self, tile_values, enable_officer=False, enable_mutant=False, enable_registered_bosses=False):
		self.t = tile_values
		self.enable_officer = enable_officer
		self.enable_mutant = enable_mutant
		self.enable_registered_bosses = enable_registered_bosses
		self.unsupported_tile_warning_count = 0

	def tile(self, name):
		try:
			return self.t[name]
		except KeyError as exc:
			raise SystemExit(f"TileTypes.h is missing {name}") from exc

	def convert_raw_level(self, data, source_name="raw map"):
		if len(data) == PAK_LEVEL_SIZE:
			# Already in FX/WOLF3D.PAK runtime orientation layout.
			return self.sanitize_packed_level(data, source_name)
		if len(data) != RAW_LEVEL_SIZE:
			raise SystemExit(f"{source_name}: expected {RAW_LEVEL_SIZE} raw bytes or {PAK_LEVEL_SIZE} packed bytes, got {len(data)}")

		layer1 = data[:MAP_SIZE * MAP_SIZE]
		layer2 = data[MAP_SIZE * MAP_SIZE:]
		outlayer = bytearray(MAP_SIZE * MAP_SIZE)
		id_data = bytearray(MAP_SIZE * MAP_SIZE)

		for y in range(MAP_SIZE):
			for x in range(MAP_SIZE):
				idx = y * MAP_SIZE + x
				l1 = layer1[idx]
				l2 = layer2[idx]
				out_tile = 0

				if l1 < AREATILE:
					if l1 == 90:
						out_tile = self.tile("Tile_Door_Generic_Vertical")
					elif l1 == 92:
						out_tile = self.tile("Tile_Door_Locked1_Vertical")
					elif l1 == 94:
						out_tile = self.tile("Tile_Door_Locked2_Vertical")
					elif l1 in (96, 98, 100):
						out_tile = self.tile("Tile_Door_Elevator_Vertical")
					elif l1 == 91:
						out_tile = self.tile("Tile_Door_Generic_Horizontal")
					elif l1 == 93:
						out_tile = self.tile("Tile_Door_Locked1_Horizontal")
					elif l1 == 95:
						out_tile = self.tile("Tile_Door_Locked2_Horizontal")
					elif l1 in (97, 99, 101):
						out_tile = self.tile("Tile_Door_Elevator_Horizontal")
					elif l1 == 21:
						above = layer1[(y - 1) * MAP_SIZE + x] if y > 0 else 0
						below = layer1[(y + 1) * MAP_SIZE + x] if y < MAP_SIZE - 1 else 0
						if (above == 0 or above >= AREATILE) or (below == 0 or below >= AREATILE):
							out_tile = 22
						else:
							out_tile = 21
					elif l1 == 25:
						out_tile = 19
					elif l1 == 0:
						out_tile = 0
					elif l1 <= self.tile("Tile_LastWall"):
						out_tile = l1
					else:
						wall_count = self.tile("Tile_LastWall") - self.tile("Tile_FirstWall") + 1
						out_tile = self.tile("Tile_FirstWall") + ((l1 - 1) % wall_count)

				if l1 == 107:
					out_tile = self.tile("Tile_SecretExit")

				out_tile = self.convert_layer2_tile(l2, out_tile, id_data, idx)
				outlayer[idx] = self.clamp_tile(out_tile, source_name, x, y)

		self.generate_ids(outlayer, id_data)
		return self.write_runtime_level(outlayer, id_data)

	def convert_layer2_tile(self, l2, out_tile, id_data, idx):
		if 19 <= l2 <= 22:
			return self.tile("Tile_PlayerStart_North") + l2 - 19
		if l2 == 99:
			return self.tile("Tile_CastleExit")

		if 180 <= l2 <= 187:
			return self.tile("Tile_Actor_Guard_Hard")
		if 144 <= l2 <= 151:
			return self.tile("Tile_Actor_Guard_Medium")
		if 108 <= l2 <= 115:
			return self.tile("Tile_Actor_Guard_Easy")
		if l2 == 124:
			return self.tile("Tile_Decoration_DeadGuard")

		if 198 <= l2 <= 205:
			return self.tile("Tile_Actor_SS_Hard")
		if 162 <= l2 <= 169:
			return self.tile("Tile_Actor_SS_Medium")
		if 126 <= l2 <= 133:
			return self.tile("Tile_Actor_SS_Easy")

		# Registered WL6 officer object ranges.  When disabled, leave the cell
		# as its background tile so shareware/current builds do not pay for
		# officer logic or placeholder sprites.
		if 188 <= l2 <= 195:
			return self.tile("Tile_Actor_Officer_Hard") if self.enable_officer else out_tile
		if 152 <= l2 <= 159:
			return self.tile("Tile_Actor_Officer_Medium") if self.enable_officer else out_tile
		if 116 <= l2 <= 123:
			return self.tile("Tile_Actor_Officer_Easy") if self.enable_officer else out_tile

		if 206 <= l2 <= 213:
			return self.tile("Tile_Actor_Dog_Hard")
		if 170 <= l2 <= 177:
			return self.tile("Tile_Actor_Dog_Medium")
		if 134 <= l2 <= 141:
			return self.tile("Tile_Actor_Dog_Easy")

		if l2 == 214:
			return self.tile("Tile_Actor_Boss")
		if self.enable_registered_bosses and l2 == 160:
			# Fake Hitlers are regular sub-boss enemies, not episode-ending bosses.
			return self.tile("Tile_Actor_FakeHitler")
		if self.enable_registered_bosses and l2 in (178, 179, 196, 197, 215):
			# Gretel/Gift/Fat/Schabbs/Hitler route to the generic boss actor.
			# Engine_bossIdForLevel() selects the actual boss slot per episode.
			return self.tile("Tile_Actor_Boss")

		# Registered WL6 mutant object ranges.
		if 252 <= l2 <= 259:
			return self.tile("Tile_Actor_Mutant_Hard") if self.enable_mutant else out_tile
		if 234 <= l2 <= 241:
			return self.tile("Tile_Actor_Mutant_Medium") if self.enable_mutant else out_tile
		if 216 <= l2 <= 223:
			return self.tile("Tile_Actor_Mutant_Easy") if self.enable_mutant else out_tile

		layer2_map = {
			24: "Tile_BlockingDecoration_Barrel",
			25: "Tile_BlockingDecoration_TableChairs",
			26: "Tile_BlockingDecoration_FloorLamp",
			27: "Tile_Decoration_Chandelier",
			28: "Tile_BlockingDecoration_HangingSkeleton",
			29: "Tile_Item_BadFood",
			30: "Tile_BlockingDecoration_Pillar",
			31: "Tile_BlockingDecoration_Tree",
			32: "Tile_Decoration_Skeleton",
			33: "Tile_BlockingDecoration_Sink",
			34: "Tile_BlockingDecoration_Plant",
			35: "Tile_BlockingDecoration_Vase",
			36: "Tile_BlockingDecoration_Table",
			37: "Tile_Decoration_OverheadLamp",
			38: "Tile_Decoration_KitchenStuff",
			39: "Tile_BlockingDecoration_SuitOfArmour",
			43: "Tile_Item_Key1",
			44: "Tile_Item_Key2",
			47: "Tile_Item_Food",
			48: "Tile_Item_FirstAid",
			49: "Tile_Item_Clip",
			50: "Tile_Item_MachineGun",
			51: "Tile_Item_ChainGun",
			52: "Tile_Item_Cross",
			53: "Tile_Item_Chalice",
			54: "Tile_Item_Bible",
			55: "Tile_Item_Crown",
			56: "Tile_Item_1UP",
			57: "Tile_BlockingDecoration_Barrel",
			58: "Tile_BlockingDecoration_Barrel",
			59: "Tile_BlockingDecoration_Barrel",
		}
		name = layer2_map.get(l2)
		if name is not None:
			return self.tile(name)

		if l2 == 98:
			id_data[idx] = out_tile & 0xff
			return self.tile("Tile_SecretPushWall")

		# Unsupported original-Wolf objects intentionally remain empty.
		return out_tile

	def generate_ids(self, outlayer, id_data):
		item_id = 0
		actor_id = 0
		first_actor = self.tile("Tile_FirstActor")
		last_actor = self.tile("Tile_LastActor")
		first_item = self.tile("Tile_FirstItem")
		last_item = self.tile("Tile_LastItem")
		secret = self.tile("Tile_SecretPushWall")

		for idx, tile in enumerate(outlayer):
			obj_id = 0
			if first_actor <= tile <= last_actor:
				obj_id = actor_id & 0xff
				actor_id += 1
			elif first_item <= tile <= last_item:
				obj_id = item_id & 0xff
				item_id += 1
			elif tile == secret:
				obj_id = id_data[idx]
			id_data[idx] = obj_id & 0xff

	def write_runtime_level(self, outlayer, id_data):
		out = bytearray()
		for y in range(MAP_SIZE):
			for x in range(MAP_SIZE):
				idx = y * MAP_SIZE + x
				out.append(outlayer[idx])
				out.append(id_data[idx])
		for x in range(MAP_SIZE):
			for y in range(MAP_SIZE):
				idx = y * MAP_SIZE + x
				out.append(outlayer[idx])
				out.append(id_data[idx])
		return bytes(out)

	def sanitize_packed_level(self, data, source_name):
		out = bytearray(data)
		for n in range(0, len(out), 2):
			out[n] = self.clamp_tile(out[n], source_name, -1, -1)
		return bytes(out)

	def clamp_tile(self, tile, source_name, x, y):
		if 0 <= tile < self.tile("NUM_TILE_TYPES"):
			return tile
		where = f" at {x},{y}" if x >= 0 else ""
		if self.unsupported_tile_warning_count < 20:
			print(f"warning: {source_name}{where}: dropping unsupported tile {tile}")
		elif self.unsupported_tile_warning_count == 20:
			print("warning: further unsupported-tile warnings suppressed")
		self.unsupported_tile_warning_count += 1
		return 0


def find_raw_maps(raw_maps_dir):
	if raw_maps_dir is None:
		return []
	root = Path(raw_maps_dir)
	if not root.exists():
		raise SystemExit(f"raw map directory not found: {root}")
	patterns = ["rawmap*.dat", "rawmap*.raw", "*.raw"]
	seen = set()
	files = []
	for pattern in patterns:
		for path in sorted(root.glob(pattern), key=natural_key):
			if path.is_file() and path.resolve() not in seen:
				seen.add(path.resolve())
				files.append(path)
	return sorted(files, key=natural_key)


def _parse_c_byte_body(body, path):
	body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
	body = re.sub(r"//.*", "", body)
	values = []
	for token in re.findall(r"0x[0-9a-fA-F]+|\b\d+\b", body):
		value = int(token, 0)
		if value < 0 or value > 255:
			raise SystemExit(f"byte value out of range in {path}: {value}")
		values.append(value)
	return bytes(values)




def _parse_patch_stream_body(body, path):
	body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
	body = re.sub(r"//.*", "", body)
	body = re.sub(r"\(\s*(?:u8|uint8_t|unsigned\s+char)\s*\)", "", body)
	values = []
	token_re = r"-\s*(?:0x[0-9a-fA-F]+|\d+)|0x[0-9a-fA-F]+|\b\d+\b|\b[A-Za-z_][A-Za-z0-9_]*\b"
	for token in re.findall(token_re, body):
		token = token.replace(" ", "")
		if token in PATCH_SYMBOLS:
			value = PATCH_SYMBOLS[token]
		elif re.fullmatch(r"-?(?:0x[0-9a-fA-F]+|\d+)", token):
			value = int(token, 0) & 0xff
		else:
			continue
		if value < 0 or value > 255:
			raise SystemExit(f"patch byte value out of range in {path}: {value}")
		values.append(value)

	if len(values) >= 2 and values[-2] == 0 and values[-1] == PATCH_SYMBOLS["PATCH_END"]:
		values.append(0)
	elif not values or PATCH_SYMBOLS["PATCH_END"] not in values:
		values.extend([0, PATCH_SYMBOLS["PATCH_END"], 0])

	if len(values) % 3 != 0:
		raise SystemExit(f"patch stream in {path} is not 3-byte aligned after PATCH_END normalization: {len(values)} bytes")
	return bytes(values)


def _parse_patch_stream_arrays(text, path, wanted_names=None):
	arrays = {}
	pattern = re.compile(r"(?:static\s+)?const\s+char\s+([A-Za-z_][A-Za-z0-9_]*)\s*\[\]\s+PROGMEM\s*=\s*\{(.*?)\};", re.S)
	for match in pattern.finditer(text):
		name = match.group(1)
		if wanted_names is not None and name not in wanted_names:
			continue
		arrays[name] = _parse_patch_stream_body(match.group(2), path)
	return arrays


def _read_text_with_local_includes(path):
	base = Path(path)
	text = base.read_text()
	parts = [text]
	for include in re.findall(r"^\s*#\s*include\s+\"([^\"]+)\"", text, flags=re.M):
		inc_path = base.parent / include
		if inc_path.exists():
			parts.append("\n/* included by make_wolfpak: " + include + " */\n")
			parts.append(inc_path.read_text())
	return "\n".join(parts)


def _parse_patch_table_stream_names(text, path):
	match = re.search(r"static\s+const\s+struct\s+PatchStruct\s+patches\s*\[\]\s+PROGMEM\s*=\s*\{(.*?)\};", text, re.S)
	if not match:
		raise SystemExit(f"could not find patches[] table in {path}")
	body = re.sub(r"/\*.*?\*/", "", match.group(1), flags=re.S)
	body = re.sub(r"//.*", "", body)
	streams = []
	for item in re.finditer(r"\{\s*([^{}]+?)\s*\}", body, re.S):
		parts = [part.strip() for part in item.group(1).split(',')]
		if len(parts) < 3:
			raise SystemExit(f"could not parse PatchStruct entry in {path}: {item.group(0)}")
		streams.append(parts[2])
	return streams

def _parse_patch_enum_value(text, symbol):
	enum_match = re.search(r"enum\s*\{(.*?)\};", text, re.S)
	if not enum_match:
		return None
	body = re.sub(r"/\*.*?\*/", "", enum_match.group(1), flags=re.S)
	body = re.sub(r"//.*", "", body)
	values = {}
	current = -1
	for raw in body.split(','):
		part = raw.strip()
		if not part:
			continue
		if '=' in part:
			name, expr = [x.strip() for x in part.split('=', 1)]
			if expr in values:
				current = values[expr]
			else:
				try:
					current = int(expr, 0)
				except ValueError:
					return None
		else:
			name = part
			current += 1
		values[name] = current
	return values.get(symbol)


def parse_music_arrays(path):
	text = Path(path).read_text()
	arrays = []
	for match in re.finditer(r"const\s+char\s+(\w+)\s*\[\]\s+PROGMEM\s*=\s*\{(.*?)\};", text, re.S):
		name = match.group(1)
		data = _parse_c_byte_body(match.group(2), path)
		arrays.append((name, data))
	return arrays


def parse_c_byte_initializer(path):
	text = Path(path).read_text()
	start = text.find("{")
	end = text.rfind("}")
	if start < 0 or end < 0 or end <= start:
		raise SystemExit(f"could not find C initializer braces in {path}")
	return _parse_c_byte_body(text[start + 1:end], path)


def parse_named_c_byte_initializer(path, array_name):
	text = Path(path).read_text()
	match = re.search(r"const\s+uint8_t\s+" + re.escape(array_name) + r"\s*\[\]\s+PROGMEM\s*=\s*\{(.*?)\};", text, re.S)
	if not match:
		raise SystemExit(f"could not find byte array {array_name} in {path}")
	return _parse_c_byte_body(match.group(1), path)


def parse_named_sprite_frames(path, array_name):
	text = Path(path).read_text()
	match = re.search(r"const\s+SpriteFrame\s+" + re.escape(array_name) + r"\s*\[\]\s+PROGMEM\s*=\s*\{(.*?)\};", text, re.S)
	if not match:
		raise SystemExit(f"could not find frame array {array_name} in {path}")
	frames = []
	for item in re.findall(r"\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\}", match.group(1)):
		frames.append(tuple(int(value) for value in item))
	if not frames:
		raise SystemExit(f"could not parse any SpriteFrame entries in {path}")
	return frames



def decode_2bpp_column_major_sprite(data, frame):
	"""Return pixels[x][y] from current Uzebox 2bpp column-major sprite data.
	The existing weapon renderer consumes columns and reads each column bottom-to-top,
	then writes to yBase + j.  This preserves that exact orientation.
	"""
	offset, width, height, _xoff = frame
	pixels = [[0 for _ in range(height)] for _ in range(width)]
	bit_index = offset
	for x in range(width):
		for y in range(height - 1, -1, -1):
			byte = data[bit_index >> 2]
			shift = (bit_index & 3) << 1
			pixels[x][y] = (byte >> shift) & 3
			bit_index += 1
	return pixels


def build_weapon_blit_resource(sprite_path, data_array, frame_array, weapon_name):
	frames = parse_named_sprite_frames(sprite_path, frame_array)
	data = parse_named_c_byte_initializer(sprite_path, data_array)
	if len(frames) < WEAPON_FRAME_COUNT:
		raise SystemExit(f"{sprite_path}: expected at least {WEAPON_FRAME_COUNT} weapon frames, got {len(frames)}")

	out = bytearray()
	blit_frames = []
	for index, frame in enumerate(frames[:WEAPON_FRAME_COUNT]):
		offset, width, height, xoff = frame
		x = (DISPLAYWIDTH >> 1) - 32 + xoff
		y_base = DISPLAYHEIGHT - height
		if x < 0 or x + width > DISPLAYWIDTH:
			raise SystemExit(f"{sprite_path}: {weapon_name} frame {index} x range outside display: x={x}, w={width}")
		if y_base < 0 or y_base + height > DISPLAYHEIGHT:
			raise SystemExit(f"{sprite_path}: {weapon_name} frame {index} y range outside display: y={y_base}, h={height}")

		page_start = y_base >> 3
		page_end = (y_base + height - 1) >> 3
		page_count = page_end - page_start + 1
		frame_offset = len(out)
		pixels = decode_2bpp_column_major_sprite(data, frame)

		# Page-major, then column-major: for each page and screen column, store
		# mask then logical-colour bits.  Logical colour is converted to the Mode 23
		# physical polarity at runtime so this resource is not tied to output polarity.
		for page in range(page_start, page_end + 1):
			for col in range(width):
				mask = 0
				value = 0
				for bit in range(8):
					screen_y = (page << 3) + bit
					sy = screen_y - y_base
					if sy < 0 or sy >= height:
						continue
					tex = pixels[col][sy]
					# Weapon path treats texel 0 and 3 as transparent, 1 as logical 0,
					# and 2 as logical 1.
					if tex == 1 or tex == 2:
						mask |= 1 << bit
						if tex == 2:
							value |= 1 << bit
				out.append(mask)
				out.append(value)

		blit_frames.append({
			"name": weapon_name,
			"frame": index,
			"offset": frame_offset,
			"x": x,
			"page": page_start,
			"width": width,
			"page_count": page_count,
		})

	return bytes(out), blit_frames


def write_weapon_blit_header(weapon_blit_frames, out_path):
	out = Path(out_path)
	out.parent.mkdir(parents=True, exist_ok=True)
	lines = [
		"#ifndef DATA_WEAPONBLITFRAMES_H_",
		"#define DATA_WEAPONBLITFRAMES_H_",
		"",
		"#include <stdint.h>",
		"#ifndef PROGMEM",
		"#define PROGMEM",
		"#endif",
		"",
		"typedef struct WeaponBlitFrame",
		"{",
		"\tuint16_t offset;",
		"\tuint8_t x;",
		"\tuint8_t page;",
		"\tuint8_t width;",
		"\tuint8_t pageCount;",
		"} WeaponBlitFrame;",
		"",
	]
	for array_name, frames in weapon_blit_frames:
		lines.append(f"const WeaponBlitFrame {array_name}[] PROGMEM = {{")
		for frame in frames:
			lines.append(f"\t{{ {frame['offset']}, {frame['x']}, {frame['page']}, {frame['width']}, {frame['page_count']} }},")
		lines.append("};")
		lines.append("")
	lines.append("#endif")
	lines.append("")
	out.write_text("\n".join(lines))

def extract_single_sprite_frame(path, frame_array, data_array, frame_index):
	frames = parse_named_sprite_frames(path, frame_array)
	data = parse_named_c_byte_initializer(path, data_array)
	if frame_index < 0 or frame_index >= len(frames):
		raise SystemExit(f"frame index {frame_index} is out of range for {path}")
	offset = frames[frame_index][0]
	if frame_index + 1 < len(frames):
		next_offset = frames[frame_index + 1][0]
	else:
		next_offset = len(data)
	if next_offset < offset or next_offset > len(data):
		raise SystemExit(f"invalid frame offsets in {path}")
	return data[offset:next_offset]


def find_boss_headers(boss_dir):
	if boss_dir is None:
		return []
	root = Path(boss_dir)
	if not root.exists():
		raise SystemExit(f"boss directory not found: {root}")
	return sorted([p for p in root.glob("*.h") if p.is_file()], key=natural_key)



def c_frame_array(name, frames):
	lines = [f"const SpriteFrame {name}[] PROGMEM = {{"]
	for off, width, height, xoff in frames:
		lines.append(f"\t{{{off},{width},{height},{xoff}}},")
	lines.append("};")
	return "\n".join(lines)


def write_registered_enemy_frames_header(officer_frames, mutant_frames, out_path):
	out = Path(out_path)
	out.parent.mkdir(parents=True, exist_ok=True)
	parts = [
		"#ifndef DATA_REGISTERED_ENEMY_FRAMES_H_",
		"#define DATA_REGISTERED_ENEMY_FRAMES_H_",
		"",
		"#ifndef PROGMEM",
		"#define PROGMEM",
		"#endif",
		"#include \"SpriteFrame.h\"",
		"",
		"/* Generated by make_wolfpak.py.  Pixel data lives in WOLF3D.PAK/SPI RAM. */",
	]
	if officer_frames:
		parts.append(c_frame_array("Data_officerSprite_frames", officer_frames))
	else:
		parts.append("#define Data_officerSprite_frames Data_guardSprite_frames")
	parts.append("")
	if mutant_frames:
		parts.append(c_frame_array("Data_mutantSprite_frames", mutant_frames))
	else:
		parts.append("#define Data_mutantSprite_frames Data_ssSprite_frames")
	parts.extend(["", "#endif"])
	out.write_text("\n".join(parts) + "\n")

def build_entries(raw_maps_dir, maps_bin, gui_dir, music_inc, sfx_header, tile_header, boss_header, boss_dir, boss_slots, player_header, player_frame, player_frame_array, player_data_array, officer_header, officer_frame_array, officer_data_array, mutant_header, mutant_frame_array, mutant_data_array, pistol_header, knife_header, machinegun_header, chaingun_header, rocket_header, rocket_frame_array, rocket_data_array, flamethrower_header, flamethrower_frame_array, flamethrower_data_array, expected_level_count=None, enable_officer=False, enable_mutant=False, enable_registered_bosses=False):
	entries = []
	weapon_blit_frames = []
	officer_frames = None
	mutant_frames = None
	converter = RawMapConverter(parse_tile_enum(tile_header), enable_officer=enable_officer, enable_mutant=enable_mutant, enable_registered_bosses=enable_registered_bosses)
	raw_maps = find_raw_maps(raw_maps_dir)

	if raw_maps:
		if expected_level_count is not None and len(raw_maps) != expected_level_count:
			raise SystemExit(f"{raw_maps_dir}: expected {expected_level_count} raw maps for this build, found {len(raw_maps)}")
		for level, path in enumerate(raw_maps):
			level_data = converter.convert_raw_level(path.read_bytes(), str(path))
			add_entry(entries, WRES_LEVEL_BASE + level, WRES_TYPE_LEVEL, level_data)
	elif maps_bin is not None:
		maps_data = Path(maps_bin).read_bytes()
		if len(maps_data) % PAK_LEVEL_SIZE != 0:
			raise SystemExit(f"maps.bin length must be a multiple of {PAK_LEVEL_SIZE}, got {len(maps_data)}")
		level_count = len(maps_data) // PAK_LEVEL_SIZE
		if expected_level_count is not None and level_count != expected_level_count:
			raise SystemExit(f"{maps_bin}: expected {expected_level_count} packed maps for this build, found {level_count}")
		for level in range(level_count):
			start = level * PAK_LEVEL_SIZE
			level_data = converter.sanitize_packed_level(maps_data[start:start + PAK_LEVEL_SIZE], f"{maps_bin} level {level}")
			add_entry(entries, WRES_LEVEL_BASE + level, WRES_TYPE_LEVEL, level_data)
	else:
		raise SystemExit("provide --raw-maps-dir or --maps-bin")

	if music_inc is not None:
		for music_id, (music_name, music_data) in enumerate(parse_music_arrays(music_inc)):
			music_data = (Path(__file__).resolve().parents[1] / 'build/audio' / f'music{music_id:02}.ad4').read_bytes()
			add_entry(entries, WRES_MUSIC_BASE + music_id, WRES_TYPE_MUSIC, music_data)

	if sfx_header is not None and Path(sfx_header).exists():
		audio_dir = Path(__file__).resolve().parents[1] / 'build/audio'
		sfx_data = (audio_dir / 'sfx.ad2').read_bytes()
		add_entry(entries, WRES_AUDIO_SFX, WRES_TYPE_SFX, sfx_data)
		entries[-1]["sfx_count"] = json.loads((audio_dir / 'audio.json').read_text())["sfx_slots"]


	# Pixel sheets live in SPI RAM; their small frame tables remain in flash.
	common = bytearray()
	defines = ["#ifndef WOLF_SPRITES_GENERATED_H", "#define WOLF_SPRITES_GENERATED_H"]
	for label, filename, array in [('GUARD', 'Guard', 'guardSprite'), ('DOG', 'Dog', 'dogSprite'), ('SS', 'SS', 'ssSprite'), ('DECORATIONS', 'Decorations', 'decorations'), ('BLOCKING', 'BlockingDecorations', 'blockingDecorations'), ('ITEMS', 'Items', 'itemSprites'), ('PROJECTILES', 'Projectiles', 'projectileSprite')]:
		defines.append(f"#define WOLF_SPI_{label}_ADDR 0x{0xa600+len(common):04x}u")
		common.extend(parse_named_c_byte_initializer(Path(__file__).resolve().parents[1]/"DataHeaders"/f"Data_{filename}.h", "Data_"+array))
	assert len(common) <= 0x5a00
	defines.extend([f"#define WOLF_COMMON_SPRITES_BYTES {len(common)}u", "#endif"])
	(Path(__file__).resolve().parents[1]/"DataHeaders/WolfSpritesGenerated.h").write_text("\n".join(defines)+"\n")
	add_entry(entries, WRES_SPRITE_COMMON, WRES_TYPE_SPRITE, bytes(common))

	boss_headers = find_boss_headers(boss_dir)
	if not boss_headers and boss_header is not None and Path(boss_header).exists():
		boss_headers = [Path(boss_header)]
	if boss_headers:
		for boss_id in range(max(1, boss_slots)):
			path = boss_headers[boss_id] if boss_id < len(boss_headers) else boss_headers[0]
			add_entry(entries, WRES_SPRITE_BOSS_BASE + boss_id, WRES_TYPE_SPRITE, parse_named_c_byte_initializer(path, "Data_bossSprite"))

	if player_header is not None and Path(player_header).exists():
		# Pack the complete player sprite sheet, not just one frame.  Player
		# sprites live in SPI RAM and use their own frame table, so this lets
		# player 2 get the same angle selection as enemies.  The default source
		# is the guard sheet until unique player art exists.
		_ = player_frame
		add_entry(entries, WRES_SPRITE_PLAYER_BASE + 0, WRES_TYPE_SPRITE, parse_named_c_byte_initializer(player_header, player_data_array))

	if enable_officer and officer_header is not None and Path(officer_header).exists():
		officer_frames = parse_named_sprite_frames(officer_header, officer_frame_array)
		add_entry(entries, WRES_SPRITE_ENEMY_OFFICER, WRES_TYPE_SPRITE, parse_named_c_byte_initializer(officer_header, officer_data_array))

	if enable_mutant and mutant_header is not None and Path(mutant_header).exists():
		mutant_frames = parse_named_sprite_frames(mutant_header, mutant_frame_array)
		add_entry(entries, WRES_SPRITE_ENEMY_MUTANT, WRES_TYPE_SPRITE, parse_named_c_byte_initializer(mutant_header, mutant_data_array))

	weapon_sources = [
		(pistol_header, "Data_pistolSprite", "Data_pistolSprite_frames", "pistol", "Data_pistolWeaponBlit_frames"),
		(knife_header, "Data_knifeSprite", "Data_knifeSprite_frames", "knife", "Data_knifeWeaponBlit_frames"),
		(machinegun_header, "Data_machinegunSprite", "Data_machinegunSprite_frames", "machinegun", "Data_machinegunWeaponBlit_frames"),
		(chaingun_header, "Data_chaingunSprite", "Data_chaingunSprite_frames", "chaingun", "Data_chaingunWeaponBlit_frames"),
		(rocket_header, rocket_data_array, rocket_frame_array, "rocket", "Data_rocketWeaponBlit_frames"),
		(flamethrower_header, flamethrower_data_array, flamethrower_frame_array, "flamethrower", "Data_flamethrowerWeaponBlit_frames"),
	]
	for weapon_id, (path, data_array, frame_array, weapon_name, blit_array) in enumerate(weapon_sources):
		if path is not None and Path(path).exists():
			blit_data, blit_frames = build_weapon_blit_resource(path, data_array, frame_array, weapon_name)
			add_entry(entries, WRES_SPRITE_WEAPON_BASE + weapon_id, WRES_TYPE_SPRITE, blit_data)
			weapon_blit_frames.append((blit_array, blit_frames))

	if gui_dir is not None:
		gui_path = Path(gui_dir)
		for name, res_id in GUI_RESOURCES:
			path = gui_path / name
			if path.exists():
				add_entry(entries, res_id, WRES_TYPE_GUI, path.read_bytes())

	return entries, weapon_blit_frames, officer_frames, mutant_frames


def write_generated_header(entries, out_path):
	level_count = sum(1 for entry in entries if WRES_LEVEL_BASE <= entry["id"] < WRES_MUSIC_BASE)
	music_count = sum(1 for entry in entries if WRES_MUSIC_BASE <= entry["id"] < 0x0200)
	boss_count = sum(1 for entry in entries if WRES_SPRITE_BOSS_BASE <= entry["id"] < WRES_SPRITE_PLAYER_BASE)
	sfx_entry = next((entry for entry in entries if entry["id"] == WRES_AUDIO_SFX), None)
	sfx_count = sfx_entry.get("sfx_count", 0) if sfx_entry is not None else 0
	sfx_bytes = len(sfx_entry["data"]) if sfx_entry is not None else 0
	out = Path(out_path)
	out.parent.mkdir(parents=True, exist_ok=True)
	out.write_text(
		"#ifndef WOLFPAK_GENERATED_H_\n"
		"#define WOLFPAK_GENERATED_H_\n\n"
		f"#define WOLFPAK_GENERATED_LEVEL_COUNT {level_count}\n"
		f"#define WOLF3D_PAK_LEVEL_COUNT {level_count}\n"
		f"#define WOLFPAK_LEVEL_COUNT {level_count}\n"
		f"#define WOLFPAK_GENERATED_MUSIC_COUNT {music_count}\n"
		f"#define WOLF3D_PAK_MUSIC_COUNT {music_count}\n"
		f"#define WOLFPAK_GENERATED_BOSS_COUNT {boss_count}\n"
		f"#define WOLFPAK_GENERATED_SFX_COUNT {sfx_count}\n"
		f"#define WOLFPAK_GENERATED_SFX_BYTES {sfx_bytes}\n"
		"#endif\n"
	)


def write_pak(entries, out_path):
	dir_offset = HEADER_SIZE
	data_offset = align_up(HEADER_SIZE + (len(entries) * ENTRY_SIZE), ALIGN)
	cursor = data_offset

	for entry in entries:
		cursor = align_up(cursor, ALIGN)
		entry["offset"] = cursor
		cursor += len(entry["data"])

	with open(out_path, "wb") as f:
		f.write(struct.pack("<IHHII", MAGIC, VERSION, len(entries), dir_offset, data_offset))
		for entry in entries:
			length = len(entry["data"])
			f.write(struct.pack(
				"<HBBIII",
				entry["id"],
				entry["type"],
				entry["flags"],
				entry["offset"],
				length,
				length,
			))

		pos = f.tell()
		if pos < data_offset:
			f.write(bytes(data_offset - pos))

		for entry in entries:
			pos = f.tell()
			if pos < entry["offset"]:
				f.write(bytes(entry["offset"] - pos))
			f.write(entry["data"])


def main():
	parser = argparse.ArgumentParser(description="Build WOLF3D.PAK for the Uzebox Wolfenduino SPI-RAM port")
	parser.add_argument("--raw-maps-dir", default=None, help="Directory of rawmap*.dat/.raw files. Each file is 8192 bytes: 64x64 wall plane, then 64x64 object plane.")
	parser.add_argument("--expected-level-count", type=int, default=None, help="Abort if the selected map source does not contain exactly this many levels.")
	parser.add_argument("--maps-bin", default=None, help="Optional preconverted WolfenduinoFX maps.bin fallback")
	parser.add_argument("--enable-officer", action="store_true", help="Convert registered WL6 officer objects. Disabled builds ignore those objects.")
	parser.add_argument("--enable-mutant", action="store_true", help="Convert registered WL6 mutant objects. Disabled builds ignore those objects.")
	parser.add_argument("--enable-registered-bosses", action="store_true", help="Convert registered WL6 boss object IDs to the generic boss actor.")
	parser.add_argument("--gui-dir", default=None, help="Optional directory containing generated GUI .bin blobs")
	parser.add_argument("--music-inc", default=None, help="Optional mconvert-generated compressed music .inc file")
	parser.add_argument("--sfx-header", default="../DataHeaders/Data_Audio.h", help="Optional generated Uzebox Data_Audio.h to export fixed-size SPI patch command slots")
	parser.add_argument("--boss-header", default="../DataHeaders/Data_Boss.h", help="Optional Data_Boss.h source to pack boss sprite pixels into WOLF3D.PAK")
	parser.add_argument("--boss-dir", default=None, help="Optional directory of Data_Boss*.h files. These become boss resources 0x0300 and up.")
	parser.add_argument("--boss-slots", type=int, default=6, help="Number of boss resource slots to emit. Missing slots duplicate boss 0 until new art exists.")
	parser.add_argument("--player-header", default="../DataHeaders/Data_Guard.h", help="Sprite header to use as the temporary multiplayer player sprite source")
	parser.add_argument("--player-frame", type=int, default=0, help="Deprecated; complete player sprite sheet is packed now")
	parser.add_argument("--player-frame-array", default="Data_guardSprite_frames", help="SpriteFrame array for the player sprite source header")
	parser.add_argument("--player-data-array", default="Data_guardSprite", help="uint8_t pixel array for the player sprite source header")
	parser.add_argument("--officer-header", default="../DataHeaders/Data_Guard.h", help="Officer sprite header source. Defaults to guard placeholder art.")
	parser.add_argument("--officer-frame-array", default="Data_guardSprite_frames", help="SpriteFrame array in --officer-header")
	parser.add_argument("--officer-data-array", default="Data_guardSprite", help="uint8_t pixel array in --officer-header")
	parser.add_argument("--mutant-header", default="../DataHeaders/Data_SS.h", help="Mutant sprite header source. Defaults to SS placeholder art.")
	parser.add_argument("--mutant-frame-array", default="Data_ssSprite_frames", help="SpriteFrame array in --mutant-header")
	parser.add_argument("--mutant-data-array", default="Data_ssSprite", help="uint8_t pixel array in --mutant-header")
	parser.add_argument("--pistol-header", default="../DataHeaders/Data_Pistol.h", help="Optional pistol sprite header to pack into WOLF3D.PAK")
	parser.add_argument("--knife-header", default="../DataHeaders/Data_Knife.h", help="Optional knife sprite header to pack into WOLF3D.PAK")
	parser.add_argument("--machinegun-header", default="../DataHeaders/Data_Machinegun.h", help="Optional machinegun sprite header to pack into WOLF3D.PAK")
	parser.add_argument("--chaingun-header", default="../DataHeaders/Data_Chaingun.h", help="Optional chaingun sprite header to pack into WOLF3D.PAK")
	parser.add_argument("--rocket-header", default="../DataHeaders/Data_Machinegun.h", help="Optional rocket launcher HUD sprite header. Defaults to machinegun placeholder art until final 768-byte art exists.")
	parser.add_argument("--rocket-frame-array", default="Data_machinegunSprite_frames", help="SpriteFrame array in --rocket-header")
	parser.add_argument("--rocket-data-array", default="Data_machinegunSprite", help="uint8_t pixel array in --rocket-header")
	parser.add_argument("--flamethrower-header", default="../DataHeaders/Data_Machinegun.h", help="Optional flamethrower HUD sprite header. Defaults to machinegun placeholder art.")
	parser.add_argument("--flamethrower-frame-array", default="Data_machinegunSprite_frames", help="SpriteFrame array in --flamethrower-header")
	parser.add_argument("--flamethrower-data-array", default="Data_machinegunSprite", help="uint8_t pixel array in --flamethrower-header")
	parser.add_argument("--tile-header", default="../Game/TileTypes.h", help="TileTypes.h used to encode the runtime tile enum")
	parser.add_argument("--generated-header", default="../DataHeaders/WolfPakGenerated.h", help="Generated header containing the packed level count")
	parser.add_argument("--weapon-blit-header", default="../DataHeaders/Data_WeaponBlitFrames.h", help="Generated header containing Mode 23 weapon blit frame metadata")
	parser.add_argument("--registered-enemy-frames-header", default="../DataHeaders/Data_RegisteredEnemyFrames.h", help="Generated frame table header for SPI-backed registered enemy sprites")
	parser.add_argument("--out", default="WOLF3D.PAK", help="Output PAK path")
	args = parser.parse_args()

	entries, weapon_blit_frames, officer_frames, mutant_frames = build_entries(args.raw_maps_dir, args.maps_bin, args.gui_dir, args.music_inc, args.sfx_header, args.tile_header, args.boss_header, args.boss_dir, args.boss_slots, args.player_header, args.player_frame, args.player_frame_array, args.player_data_array, args.officer_header, args.officer_frame_array, args.officer_data_array, args.mutant_header, args.mutant_frame_array, args.mutant_data_array, args.pistol_header, args.knife_header, args.machinegun_header, args.chaingun_header, args.rocket_header, args.rocket_frame_array, args.rocket_data_array, args.flamethrower_header, args.flamethrower_frame_array, args.flamethrower_data_array, args.expected_level_count, args.enable_officer, args.enable_mutant, args.enable_registered_bosses)
	from build_visibility import append_entries
	append_entries(entries)
	write_pak(entries, args.out)
	write_generated_header(entries, args.generated_header)
	write_weapon_blit_header(weapon_blit_frames, args.weapon_blit_header)
	write_registered_enemy_frames_header(officer_frames, mutant_frames, args.registered_enemy_frames_header)

	print(f"wrote {args.out}: {len(entries)} entries")
	print(f"wrote {args.generated_header}")
	print(f"wrote {args.weapon_blit_header}")
	print(f"wrote {args.registered_enemy_frames_header}")
	for entry in entries:
		print(f"  id=0x{entry['id']:04x} type={entry['type']} offset=0x{entry['offset']:06x} len={len(entry['data'])}")


if __name__ == "__main__":
	main()
