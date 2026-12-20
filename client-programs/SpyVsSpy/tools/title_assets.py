"""Decode the original title graphics command stream and sprite records.

The format is derived from $D664/$91BC/$9232 (background rectangles),
$D708/$D758 (sprite text), and $916A (sprite metasprite records).
No screenshot, emulator state, redrawn glyph, or external game art is an input.
"""
from rom import chr_pixels
from background_assets import compile_background
import json

# Platform conversion calibration, not game artwork. These digital RGB values
# were measured against the installed FCEUX reference's default palette for
# the NES color codes used by this title. The original palette *codes* and all
# pixels are read from ROM below. The Uzebox DAC necessarily quantizes RGB.
TITLE_REFERENCE_RGB = {0x0f: (0, 0, 0), 0x11: (0, 120, 248),
                       0x16: (248, 56, 0), 0x27: (252, 160, 68),
                       0x2a: (88, 216, 84), 0x30: (252, 252, 252),
                       0x37: (252, 224, 168)}


def dac(rgb):
    r, g, b = rgb
    return round(r*7/255) | (round(g*7/255) << 3) | (round(b*3/255) << 6)


def compile_title(title, pair_encode, pair_indices):
    pixels = title["pixels"]
    colors = [title["background_palette"][0]] + sorted((set(pixels) | set(title["background"])) - {title["background_palette"][0]})
    if len(colors) > 15:
        raise ValueError("Title exceeds native pair palette; do not silently reduce colors")
    color_index = {color: i for i, color in enumerate(colors)}
    background, background_metadata = compile_background(
        bytes(color_index[color] for color in title["background"]), title["background_values"], pair_encode)
    native_colors = [dac(TITLE_REFERENCE_RGB[color]) for color in colors] + [0]*(15-len(colors))
    native_pixels = bytes(native_colors[color_index[color]] for color in pixels)
    color_map = [{"index": i, "nes_code": color, "reference_rgb": TITLE_REFERENCE_RGB[color],
                  "uzebox_dac": native_colors[i]} for i, color in enumerate(colors)]
    files = {"title/"+path: data for path, data in background.items()}
    source_map = bytearray(1024)
    for ty in range(30):
        for tx in range(32):
            attribute = title["nametable"][960+(ty//4)*8+tx//4]
            shift = ((ty & 2) | ((tx & 2) >> 1))*2
            palette = (attribute >> shift) & 3
            key = palette*256+title["nametable"][ty*32+tx]
            tile_id = background["vram.bin"][ty*33+tx]
            assert source_map[key] in (0, tile_id), "Source tile/palette must map consistently"
            source_map[key] = tile_id
    files["title/source-map.bin"] = bytes(source_map)
    oam = title["oam"]
    oam_all = oam + bytes([240, 0, 0, 0])*(64-len(oam)//4)
    files.update({"title/oam-all.bin": oam_all,
                  "title/sprite-colors.bin": bytes(color_index.get(code & 63, 0) for code in title["sprite_palette"]),
                  "title/config.inc": (f"#define SPY_TITLE_PINNED {background_metadata['ram_tiles']}\n"
                                       "#define SPY_TITLE_LEFT 0\n#define SPY_TITLE_SPRITES 1\n").encode(),
                  "title/palette.bin": bytes(native_colors[index] for index in pair_indices[:254]) + b"\0\0",
                  "title/pixels-dac.bin": native_pixels,
                  "title/color-map.json": (json.dumps(color_map, indent=2) + "\n").encode()})
    metadata = {**background_metadata, "global_palette_colors": len(colors), "runtime_sprite_composition": True,
                "color_conversion": "nearest BBGGGRRR from reference digital RGB; original NES codes retained",
                "logical_width": 256, "logical_height": 240}
    return files, metadata


def decode_title(rom):
    def byte(address):
        if not 0x8000 <= address <= 0xffff:
            raise ValueError(f"Title data pointer outside ROM: {address:04X}")
        return rom.prg[address - 0x8000]
    def word(address):
        return byte(address) | (byte(address+1) << 8)
    nametable = bytearray([255]*960 + [0]*64)
    commands = []
    address = 0xd68f
    while byte(address):
        x, y = byte(address), byte(address+1)
        pointer, palette = word(address+2), byte(address+4)
        command = byte(pointer)
        if command < 25:
            width, height = command // 5 + 1, command % 5 + 1
        else:
            width, height = {25: (2, 6), 26: (1, 6), 27: (2, 7), 28: (1, 7)}[command]
        for yy in range(height):
            for xx in range(width):
                tx, ty = x + xx, y + yy
                if not (0 <= tx < 32 and 0 <= ty < 30):
                    raise ValueError("Title background record exceeds nametable")
                nametable[ty*32+tx] = byte(pointer+1+yy*width+xx)
                attribute = 960 + (ty//4)*8 + tx//4
                shift = ((ty & 2) | ((tx & 2) >> 1))*2
                nametable[attribute] = (nametable[attribute] & ~(3 << shift)) | (palette << shift)
        commands.append({"record": address, "data": pointer, "command": command,
                         "x": x, "y": y, "width": width, "height": height, "palette": palette})
        address += 5
    oam = bytearray()
    for i in range(128):
        offset = byte(0xd733+i)
        if offset == 0x80:
            break
        pointer = 0xd79e+offset
        x, y, palette = byte(pointer), byte(pointer+1), byte(pointer+2)
        pointer += 3
        while byte(pointer) != 0x80:
            oam.extend(((y-1) & 255, byte(pointer), palette, x))
            x = (x+8) & 255
            pointer += 1
    else:
        raise ValueError("Unterminated title sprite text directory")
    pointer = 0xd73f
    while byte(pointer) != 0x80:
        dx, dy, attr, tile = (byte(pointer+i) for i in range(4))
        oam.extend(((80+dy-1) & 255, tile, attr, (116+dx) & 255))
        pointer += 4
    if len(oam) > 256:
        raise ValueError("Title OAM exceeds NES capacity")
    background_palette = bytes(byte(word(0xc345)+i) for i in range(16))
    sprite_palette = bytes(byte(word(0xc34b)+i) for i in range(16))
    tiles = chr_pixels(rom.chr)
    background_values = bytearray(256*240)
    pixels = bytearray(256*240)
    for y in range(240):
        for x in range(256):
            index = (y//8)*32+x//8
            attribute = nametable[960+(y//32)*8+x//32]
            shift = (((y//8) & 2) | (((x//8) & 2) >> 1))*2
            palette = (attribute >> shift) & 3
            value = tiles[nametable[index]][(y%8)*8+x%8]
            background_values[y*256+x] = value
            pixels[y*256+x] = background_palette[palette*4+value if value else 0] & 63
    background = bytes(pixels)
    # Lowest OAM index wins, including a behind-background sprite which
    # prevents later sprites from appearing through an opaque background.
    owned = bytearray(256*240)
    for i in range(0, len(oam), 4):
        y0, tile, attr, x0 = oam[i:i+4]
        y0 += 1
        for y in range(8):
            for x in range(8):
                xx, yy = x0+x, y0+y
                if xx >= 256 or yy >= 240:
                    continue
                source_x, source_y = (7-x if attr & 0x40 else x), (7-y if attr & 0x80 else y)
                value = tiles[256+tile][source_y*8+source_x]
                offset = yy*256+xx
                if not value or owned[offset]:
                    continue
                owned[offset] = 1
                if not attr & 0x20 or not background_values[offset]:
                    pixels[offset] = sprite_palette[(attr & 3)*4+value] & 63
    return {"nametable": bytes(nametable), "oam": bytes(oam), "pixels": bytes(pixels),
            "background": background, "background_values": bytes(background_values),
            "background_palette": background_palette, "sprite_palette": sprite_palette,
            "commands": commands}
