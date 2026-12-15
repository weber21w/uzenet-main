#!/usr/bin/env python3
"""Rebuild Jump'n Bump graphics for the legacy Mode-3 and Mode-18 paths.

Mode 18 currently uses the compact 8-bit background as a timing baseline plus
an always-visible 240x8 horizontal HUD.  The script also emits the lossless
RGB332 row-dictionary representation of the original 352x256 playfield and a
scanline-major 16-bit SPI row-VRAM blob for the next renderer pass.
"""
from collections import Counter
from pathlib import Path

try:
    from PIL import Image
except ImportError as exc:
    raise SystemExit("Pillow is required: python3 -m pip install Pillow") from exc

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "data"
PNG = DATA / "resources" / "png"
MAP = DATA / "resources" / "level-compact.map"

BG_W, BG_H = 44, 32
BG_PLAYFIELD_TILES = 192
HUD_ROWS = 1
HUD_VISIBLE_COLS = 30
HUD_BG_ID = BG_PLAYFIELD_TILES
HUD_DIGIT0_ID = HUD_BG_ID + 1
HUD_ICON0_ID = HUD_DIGIT0_ID + 10
BG_TOTAL_TILES = HUD_ICON0_ID + 4
TRANSPARENT = 0xCF


def rgb332(r, g, b):
    return ((b >> 6) << 6) | ((g >> 5) << 3) | (r >> 5)


def emit8(values, width=16):
    values = list(values)
    return "\n".join(
        "\t" + ",".join(f"0x{v:02X}" for v in values[i:i + width]) + ","
        for i in range(0, len(values), width)
    )


def emit16(values, width=12):
    values = list(values)
    return "\n".join(
        "\t" + ",".join(f"0x{v:04X}" for v in values[i:i + width]) + ","
        for i in range(0, len(values), width)
    )


def seven_segment_digit(n, fg=0xFF, bg=0x00):
    # 1-pixel strokes inside an 8x8 cell. Segment order a,b,c,d,e,f,g.
    segs = {
        0: "abcdef", 1: "bc", 2: "abdeg", 3: "abcdg", 4: "bcfg",
        5: "acdfg", 6: "acdefg", 7: "abc", 8: "abcdefg", 9: "abcdfg",
    }[n]
    p = [bg] * 64
    def h(y):
        for x in range(2, 6): p[y * 8 + x] = fg
    def v(x, y0, y1):
        for y in range(y0, y1 + 1): p[y * 8 + x] = fg
    if "a" in segs: h(1)
    if "g" in segs: h(3)
    if "d" in segs: h(6)
    if "f" in segs: v(1, 1, 3)
    if "b" in segs: v(6, 1, 3)
    if "e" in segs: v(1, 3, 6)
    if "c" in segs: v(6, 3, 6)
    return p


def representative_player_colors(sprite_image):
    out = []
    for player in range(4):
        # Nine 16x16 animation frames per color at the start of sprites.png.
        y0 = player * 9 * 16
        colors = []
        for y in range(y0, y0 + 9 * 16):
            for x in range(16):
                r, g, b, a = sprite_image.getpixel((x, y))
                v = rgb332(r, g, b)
                if a < 128 or v in (0xC7, 0xCF):
                    continue
                colors.append(v)
        if not colors:
            out.append(0xFF)
        else:
            out.append(Counter(colors).most_common(1)[0][0])
    return out


def hud_tiles(sprite_image):
    # Dark neutral background and a light separator/border. RGB332 byte order is
    # BBGGGRRR; these values are intentionally direct palette bytes.
    bg = 0x49
    tiles = [[bg] * 64]
    for n in range(10):
        tiles.append(seven_segment_digit(n, fg=0xFF, bg=bg))
    for color in representative_player_colors(sprite_image):
        tile = [bg] * 64
        for y in range(1, 7):
            for x in range(1, 7):
                tile[y * 8 + x] = color
        # tiny white eye/identity mark keeps very dark colors readable
        tile[2 * 8 + 5] = 0xFF
        tiles.append(tile)
    return tiles


def build_background():
    bank = Image.open(PNG / "tiles-compact-bank.png").convert("RGB")
    sprite_image = Image.open(PNG / "sprites.png").convert("RGBA")
    if bank.size != (128, 96):
        raise SystemExit(f"compact bank must be 128x96, got {bank.size}")
    tile_map = MAP.read_bytes()
    if len(tile_map) != BG_W * BG_H:
        raise SystemExit(f"compact map must be {BG_W * BG_H} bytes")
    if max(tile_map) >= BG_PLAYFIELD_TILES or len(set(tile_map)) != BG_PLAYFIELD_TILES:
        raise SystemExit("compact map must use exactly tile indices 0..191")

    pixels = []
    for tile in range(BG_PLAYFIELD_TILES):
        tx, ty = tile % 16, tile // 16
        for y in range(8):
            for x in range(8):
                r, g, b = bank.getpixel((tx * 8 + x, ty * 8 + y))
                pixels.append(rgb332(r, g, b))

    for tile in hud_tiles(sprite_image):
        pixels.extend(tile)

    hud = [HUD_BG_ID] * (BG_W * HUD_ROWS)
    # Single 8-pixel HUD row: four 7-tile score cells within the 30-tile strip.
    # [icon][space][10s][1s][space][space][space]
    for i in range(4):
        x = 1 + i * 7
        hud[x] = HUD_ICON0_ID + i
        hud[x + 2] = HUD_DIGIT0_ID
        hud[x + 3] = HUD_DIGIT0_ID

    score_x = [1 + i * 7 + 2 for i in range(4)]
    text = f"""/* Auto-generated compact Mode-18 bring-up background + HUD.
 * Source: data/resources/png/tiles-compact-bank.png + level-compact.map
 * Playfield: 44x32 map using 192 compact tiles. HUD: fixed 44x1 map row;
 * only the first 30 columns are displayed by the 240-pixel split.
 */
#define JNB_BG_WIDTH {BG_W}
#define JNB_BG_HEIGHT {BG_H}
#define JNB_BG_PLAYFIELD_TILE_COUNT {BG_PLAYFIELD_TILES}
#define JNB_BG_TILE_COUNT {BG_TOTAL_TILES}
#define JNB_BG_MAP_CELLS {BG_W * BG_H}
#define JNB_HUD_ROWS {HUD_ROWS}
#define JNB_HUD_MAP_CELLS {BG_W * HUD_ROWS}
#define JNB_VIDEO_MAP_HEIGHT {BG_H + HUD_ROWS}
#define JNB_HUD_BG_TILE {HUD_BG_ID}
#define JNB_HUD_DIGIT0_TILE {HUD_DIGIT0_ID}
#define JNB_HUD_ICON0_TILE {HUD_ICON0_ID}
#define JNB_HUD_SCORE_X0 {score_x[0]}
#define JNB_HUD_SCORE_X1 {score_x[1]}
#define JNB_HUD_SCORE_X2 {score_x[2]}
#define JNB_HUD_SCORE_X3 {score_x[3]}

const unsigned char jnb_bg_map[JNB_BG_MAP_CELLS] PROGMEM = {{
{emit8(tile_map, 22)}
}};

const unsigned char jnb_hud_map[JNB_HUD_MAP_CELLS] PROGMEM = {{
{emit8(hud, 22)}
}};

const unsigned char tile_data[JNB_BG_TILE_COUNT*64] PROGMEM = {{
{emit8(pixels)}
}};
"""
    (DATA / "gameplay_bg.inc").write_text(text, encoding="utf-8")


def build_sprites():
    image = Image.open(PNG / "sprites.png").convert("RGBA")
    if image.width % 8 or image.height % 8:
        raise SystemExit("sprite image dimensions must be multiples of 8")
    tile_count = (image.width // 8) * (image.height // 8)
    if tile_count != 198:
        raise SystemExit(f"expected 198 sequential sprite tiles, got {tile_count}")

    pixels = []
    for ty in range(image.height // 8):
        for tx in range(image.width // 8):
            for y in range(8):
                for x in range(8):
                    r, g, b, a = image.getpixel((tx * 8 + x, ty * 8 + y))
                    pixels.append(TRANSPARENT if a < 128 else rgb332(r, g, b))

    text = f"""/* Auto-generated legacy Mode-3 sprite bank.\n * Source: data/resources/png/sprites.png\n */
#define SPRITE_DATA_SIZE {tile_count}
#define JNB_PLAYER_FRAMES_PER_COLOR 9
#define JNB_PLAYER_COLOR_COUNT 4
#define JNB_PLAYER_SPRITE_TILE_COUNT {4 * 9 * 4}

const unsigned char sprite_data[SPRITE_DATA_SIZE*64] PROGMEM = {{
{emit8(pixels)}
}};
"""
    (DATA / "sprites.inc").write_text(text, encoding="utf-8")

    # Mode 18: the four player-color banks use identical silhouettes and only
    # recolor a very small set of RGB332 materials.  Store one set of nine
    # 16x16 material-ID frames plus one shared mask bank.  A 4x16 palette
    # restores the original per-player RGB332 pixel exactly at compositing
    # time.  This removes most of the duplicated sprite flash without changing
    # animation geometry or transparency.
    color_frames = []
    color_masks = []
    for color in range(4):
        frames = []
        masks = []
        for local in range(9):
            frame = color * 9 + local
            y0 = frame * 16
            fp = []
            fm = []
            for y in range(16):
                mask0 = mask1 = 0
                for x in range(16):
                    r, g, b, a = image.getpixel((x, y0 + y))
                    v = rgb332(r, g, b)
                    opaque = a >= 128 and v not in (0xC7, 0xCF)
                    fp.append(v if opaque else 0)
                    if opaque:
                        if x < 8: mask0 |= 0x80 >> x
                        else: mask1 |= 0x80 >> (x - 8)
                fm.extend((mask0, mask1))
            frames.append(fp)
            masks.append(fm)
        color_frames.append(frames)
        color_masks.append(masks)

    # All four color variants must have exactly the same transparency shape.
    for color in range(1, 4):
        if color_masks[color] != color_masks[0]:
            raise AssertionError(f"Mode-18 rabbit mask differs for color {color}")

    # Material zero is reserved for transparent/background.  Each opaque pixel
    # is represented by the tuple of its exact RGB332 values for P1..P4.
    material_ids = {}
    materials = []
    frame_materials = []
    for local in range(9):
        for pos in range(256):
            y, x = divmod(pos, 16)
            m = color_masks[0][local]
            opaque = bool(m[y * 2 + (x >> 3)] & (0x80 >> (x & 7)))
            if not opaque:
                frame_materials.append(0)
                continue
            tup = tuple(color_frames[color][local][pos] for color in range(4))
            mid = material_ids.get(tup)
            if mid is None:
                mid = len(materials) + 1
                if mid >= 16:
                    raise AssertionError("Mode-18 rabbit material count exceeds 4-bit/16-entry palette")
                material_ids[tup] = mid
                materials.append(tup)
            frame_materials.append(mid)

    # Pass 22: fur gibs reuse the rabbit material palettes.  Their pixels are
    # colour-for-colour tuples like the rabbits', so add any missing tuples.
    fur = load_fur_gibs()
    for tup in fur["tuples"]:
        if tup not in material_ids:
            mid = len(materials) + 1
            if mid >= 16:
                raise AssertionError("fur gib materials exceed the 16-entry palette")
            material_ids[tup] = mid
            materials.append(tup)

    palettes = [[0] * 16 for _ in range(4)]
    for mid, tup in enumerate(materials, 1):
        for color in range(4):
            palettes[color][mid] = tup[color]

    # Prove exact reconstruction of all 36 source frames before emitting.
    for color in range(4):
        for local in range(9):
            rebuilt = [palettes[color][mid] if mid else 0
                       for mid in frame_materials[local * 256:(local + 1) * 256]]
            if rebuilt != color_frames[color][local]:
                raise AssertionError(("material reconstruction mismatch", color, local))

    shared_masks = [v for frame in color_masks[0] for v in frame]
    flat_palettes = [v for pal in palettes for v in pal]
    m18 = f"""/* Auto-generated Mode-18 rabbit sprites.
 * Nine shared 16x16 material-ID frames reproduce all four player colors.
 * The 4x16 RGB332 material palette is copied to SRAM at startup so the hot
 * compositor adds only one SRAM lookup per opaque pixel.  Masks are shared.
 */
#define JNB_PLAYER_FRAMES_PER_COLOR 9
#define JNB_PLAYER_COLOR_COUNT 4
#define JNB_M18_PLAYER_FRAME_COUNT 9
#define JNB_M18_PLAYER_PIXELS_PER_FRAME 256
#define JNB_M18_PLAYER_MASK_BYTES_PER_FRAME 32
#define JNB_M18_MATERIAL_COUNT {len(materials)}

const unsigned char __attribute__((aligned(16))) jnb_m18_player_pixels[JNB_M18_PLAYER_FRAME_COUNT*256] PROGMEM = {{
{emit8(frame_materials)}
}};

const unsigned char jnb_m18_player_masks[JNB_M18_PLAYER_FRAME_COUNT*32] PROGMEM = {{
{emit8(shared_masks)}
}};

const unsigned char __attribute__((aligned(16))) jnb_m18_material_palettes_flash[JNB_PLAYER_COLOR_COUNT*16] PROGMEM = {{
{emit8(flat_palettes)}
}};
"""
    (DATA / "mode18_sprites.inc").write_text(m18, encoding="utf-8")
    build_gib_templates(fur, material_ids)


# ---------------------------------------------------------------------------
# Pass 22: gib particles from the original objects.pcx (objects.txt rects).
# Code image n is objects.txt "image: n+1".  Fur: 44 + colour*8 + direction;
# flesh: 76..79.  Rects are (x, y, w, h); hotspots are ignored on Uzebox.
OBJ_PCX = DATA / "resources" / "pcx" / "objects.pcx"
FUR_RECTS = [
    # objects.txt images 45..76 (code 44..75): colour 0..3 x direction 0..7
    (256, 42, 6, 4), (288, 42, 6, 5), (320, 42, 4, 6), (352, 42, 5, 6), (0, 56, 6, 4), (32, 56, 6, 5), (64, 56, 4, 6), (96, 56, 5, 6),
    (128, 56, 6, 4), (160, 56, 6, 5), (192, 56, 4, 6), (224, 56, 5, 6), (256, 56, 6, 4), (288, 56, 6, 5), (320, 56, 4, 6), (352, 56, 5, 6),
    (0, 70, 6, 4), (32, 70, 6, 5), (64, 70, 4, 6), (96, 70, 5, 6), (128, 70, 6, 4), (160, 70, 6, 5), (192, 70, 4, 6), (224, 70, 5, 6),
    (256, 70, 6, 4), (288, 70, 6, 5), (320, 70, 4, 6), (352, 70, 5, 6), (0, 84, 6, 4), (32, 84, 6, 5), (64, 84, 4, 6), (96, 84, 5, 6),
]
# objects.txt images 77..80 (code 76..79)
FLESH_RECTS = [(128, 84, 5, 4), (160, 84, 4, 4), (192, 84, 2, 3), (224, 84, 1, 1)]


def _pcx_rect(img, pal, rect):
    x, y, w, h = rect
    px = []
    for yy in range(h):
        for xx in range(w):
            i = img.getpixel((x + xx, y + yy))
            px.append(None if i == 0 else rgb332(*pal[i * 3:i * 3 + 3]))
    return w, h, px


def load_fur_gibs():
    img = Image.open(OBJ_PCX)
    pal = img.getpalette()
    frames = [_pcx_rect(img, pal, r) for r in FUR_RECTS]
    tuples = []
    shapes = []
    for d in range(8):
        cols = [frames[c * 8 + d] for c in range(4)]
        w, h, p0 = cols[0]
        for c in range(1, 4):
            if (cols[c][0], cols[c][1], [v is None for v in cols[c][2]]) != (w, h, [v is None for v in p0]):
                raise AssertionError(("fur shape differs between colours", d, c))
        tup_px = []
        for k in range(w * h):
            if p0[k] is None:
                tup_px.append(None)
                continue
            tup = tuple(cols[c][2][k] for c in range(4))
            if tup not in tuples:
                tuples.append(tup)
            tup_px.append(tup)
        shapes.append((w, h, tup_px))
    flesh = [_pcx_rect(img, pal, r) for r in FLESH_RECTS]
    return {"tuples": tuples, "shapes": shapes, "flesh": flesh}


def build_gib_templates(fur, material_ids):
    pix = []
    masks = []
    entries = []  # (pix_off, mask_off, w, h, palette_colour or None)

    def add(w, h, values, colour):
        if w > 8 or h > 16:
            raise AssertionError("gib template exceeds 8x16")
        po, mo = len(pix), len(masks)
        for y in range(h):
            m = 0
            for x in range(w):
                v = values[y * w + x]
                pix.append(0 if v is None else v)
                if v is not None:
                    m |= 0x80 >> x
            masks.append(m)
        entries.append((po, mo, w, h, colour))

    # Templates 0..3: flesh (raw RGB332).  4..11: fur by direction; its
    # colour comes from the particle's palette-select bits (rabbit palettes).
    for w, h, px in fur["flesh"]:
        add(w, h, px, None)
    for w, h, tpx in fur["shapes"]:
        add(w, h, [None if t is None else material_ids[t] for t in tpx], 0)

    lines = []
    for po, mo, w, h, colour in entries:
        pal = "0" if colour is None else f"&jnb_m18_material_palettes_flash[{colour * 16}]"
        lines.append(
            "    { .x = 0, .y = 0, "
            f".width = {w}, .height = {h}, .pixel_stride = {w}, .mask_stride = 1, "
            f".pixels = &jnb_gib_pixels[{po}], .mask = &jnb_gib_masks[{mo}], "
            f".palette = {pal}, .flags = 0, .view_mask = 1 }},")
    text = f"""/* Auto-generated Mode-18 gib particle templates (Pass 22).
 * Source: data/resources/pcx/objects.pcx, original objects.txt rectangles.
 * 0..3 flesh (raw RGB332), 4 + direction: fur (rabbit materials).  A gib's
 * template byte carries (colour+1)<<5 to pick the victim's palette.
 * Requires M18_SPRITE_MATERIALS, M18_SPRITE_FLIPS, M18_SPRITE_VIEW_MASKS and
 * M18_SPRITE_PALETTE_PGM (palette pointers refer to flash).
 */
#define JNB_GIB_TEMPLATE_COUNT {len(entries)}
#define JNB_GIB_FLESH_BASE 0
#define JNB_GIB_FUR_BASE 4

const unsigned char jnb_gib_pixels[{len(pix)}] PROGMEM = {{
{emit8(pix)}
}};

const unsigned char jnb_gib_masks[{len(masks)}] PROGMEM = {{
{emit8(masks)}
}};

const M18Sprite m18_particle_templates[JNB_GIB_TEMPLATE_COUNT] PROGMEM = {{
{chr(10).join(lines)}
}};

const unsigned char *const m18_particle_palettes[4] PROGMEM = {{
    &jnb_m18_material_palettes_flash[0], &jnb_m18_material_palettes_flash[16],
    &jnb_m18_material_palettes_flash[32], &jnb_m18_material_palettes_flash[48],
}};
"""
    (DATA / "mode18_gibs.inc").write_text(text, encoding="utf-8")


# Spring frames (objects.txt images 1..6 = code frames 0..5): x, y, w, h, hx, hy
SPRING_RECTS = [(0, 0, 17, 7, 0, 3), (32, 0, 17, 8, 0, 4), (64, 0, 17, 12, 0, 8),
                (96, 0, 17, 10, 0, 6), (128, 0, 17, 8, 0, 4), (160, 0, 17, 7, 0, 3)]
SPRING_WX, SPRING_WY = 144, 224
SPRING_TX, SPRING_TY = 18, 27


def build_spring_tiles(bg_rgb, logical_tiles, logical_ids):
    obj = Image.open(OBJ_PCX)
    pal = obj.getpalette()
    frames = []
    for (x, y, w, h, hx, hy) in SPRING_RECTS:
        ox, oy = SPRING_WX - hx, SPRING_WY - hy
        if not (SPRING_TX * 8 <= ox and ox + w <= (SPRING_TX + 3) * 8 and
                SPRING_TY * 8 <= oy and oy + h <= (SPRING_TY + 2) * 8):
            raise AssertionError("spring frame leaves its 3x2 tile block")
        ids = []
        for cy in range(2):
            for cx in range(3):
                px0, py0 = (SPRING_TX + cx) * 8, (SPRING_TY + cy) * 8
                tile = bytearray()
                for yy in range(8):
                    for xx in range(8):
                        X, Y = px0 + xx, py0 + yy
                        v = rgb332(*bg_rgb.getpixel((X, Y)))
                        if ox <= X < ox + w and oy <= Y < oy + h:
                            i = obj.getpixel((x + X - ox, y + Y - oy))
                            if i:
                                v = rgb332(*pal[i * 3:i * 3 + 3])
                        tile.append(v)
                tile = bytes(tile)
                tid = logical_ids.get(tile)
                if tid is None:
                    tid = len(logical_tiles)
                    logical_ids[tile] = tid
                    logical_tiles.append(tile)
                ids.append(tid)
        frames.append(ids)
    return frames


def _pack_row_vram(row_ids, width):
    """Pack scanline-major row IDs with a tiny vertical-delta codec."""
    if len(row_ids) % width:
        raise ValueError("row ID stream is not an integer number of scanlines")
    lines = len(row_ids) // width
    out = bytearray()
    prev = list(row_ids[:width])
    for v in prev:
        out += bytes((v & 0xff, (v >> 8) & 0xff))
    for y in range(1, lines):
        cur = list(row_ids[y * width:(y + 1) * width])
        ops = []
        payload = bytearray()
        for a, b in zip(prev, cur):
            d = b - a
            if d == 0:
                op = 0
            elif d == 1:
                op = 1
            elif -128 <= d <= 127:
                op = 2
                payload.append(d & 0xff)
            else:
                op = 3
                payload += bytes((b & 0xff, (b >> 8) & 0xff))
            ops.append(op)
        for i in range(0, width, 4):
            b = 0
            for k in range(4):
                if i + k < width:
                    b |= (ops[i + k] & 3) << (k * 2)
            out.append(b)
        out += payload
        prev = cur
    return bytes(out)


def _unpack_row_vram(blob, width, lines):
    p = 0
    prev = []
    for _ in range(width):
        prev.append(blob[p] | (blob[p + 1] << 8))
        p += 2
    out = list(prev)
    opbytes = (width + 3) // 4
    for _y in range(1, lines):
        ops = blob[p:p + opbytes]
        p += opbytes
        cur = []
        for x in range(width):
            op = (ops[x >> 2] >> ((x & 3) * 2)) & 3
            if op == 0:
                v = prev[x]
            elif op == 1:
                v = prev[x] + 1
            elif op == 2:
                d = blob[p]
                p += 1
                if d & 0x80:
                    d -= 256
                v = prev[x] + d
            else:
                v = blob[p] | (blob[p + 1] << 8)
                p += 2
            cur.append(v)
        out.extend(cur)
        prev = cur
    if p != len(blob):
        raise AssertionError((p, len(blob)))
    return out


def _pack_fixed_bits(values, bits):
    out = bytearray()
    acc = 0
    nbits = 0
    mask = (1 << bits) - 1
    for v in values:
        if v < 0 or v > mask:
            raise ValueError((v, bits))
        acc |= int(v) << nbits
        nbits += bits
        while nbits >= 8:
            out.append(acc & 0xff)
            acc >>= 8
            nbits -= 8
    if nbits:
        out.append(acc & 0xff)
    return bytes(out)


def _unpack_fixed_bits(blob, count, bits):
    out = []
    acc = 0
    nbits = 0
    p = 0
    mask = (1 << bits) - 1
    while len(out) < count:
        while nbits < bits:
            acc |= blob[p] << nbits
            p += 1
            nbits += 8
        out.append(acc & mask)
        acc >>= bits
        nbits -= bits
    return out


def build_exact_row_dictionary():
    """Build lossless RGB332 rows plus compact tile metadata for exact Mode 18.

    Pass 18 keeps the scanline-major 16-bit pointer VRAM in SPI RAM, but the
    cold-start flash source is tile-oriented.  That gives foreground code a
    cheap random-access way to prepare the two left-edge row pointers for every
    visible scanline without rereading SPI RAM before VSync.
    """
    image = Image.open(PNG / "bg.png").convert("RGB")
    sprite_image = Image.open(PNG / "sprites.png").convert("RGBA")
    if image.size != (352, 256):
        raise SystemExit(f"exact background must be 352x256, got {image.size}")

    # Exact 8x8 arena tile dictionary and 44x32 logical tile map.
    arena_tiles = []
    arena_tile_ids = {}
    arena_map = []
    for ty in range(BG_H):
        for tx in range(BG_W):
            tile = bytes(
                rgb332(*image.getpixel((tx * 8 + x, ty * 8 + y)))
                for y in range(8) for x in range(8)
            )
            tid = arena_tile_ids.get(tile)
            if tid is None:
                tid = len(arena_tiles)
                arena_tile_ids[tile] = tid
                arena_tiles.append(tile)
            arena_map.append(tid)

    if len(arena_tiles) != 820:
        raise SystemExit(f"unexpected exact tile count: {len(arena_tiles)}")

    # Add the one-row HUD tiles to the same logical tile dictionary.  They do
    # not count toward JNB_EXACT_BG_TILE_COUNT (the arena remains exactly 820),
    # but sharing the row dictionary lets the raster use one representation.
    htiles = [bytes(t) for t in hud_tiles(sprite_image)]
    logical_tiles = list(arena_tiles)
    logical_ids = {tile: i for i, tile in enumerate(logical_tiles)}
    hud_tile_ids = []
    for tile in htiles:
        tid = logical_ids.get(tile)
        if tid is None:
            tid = len(logical_tiles)
            logical_ids[tile] = tid
            logical_tiles.append(tile)
        hud_tile_ids.append(tid)

    # Pass 22: spring board (original OBJ_SPRING at levelmap row 14, col 9,
    # i.e. world (144,224)).  Each of its six animation frames is composited
    # over bg.png into a 3x2 block of logical tiles; the runtime patches the
    # SPI row-pointer VRAM to animate it, so it never costs a sprite.
    spring_ids = build_spring_tiles(image, logical_tiles, logical_ids)

    hud_map = [hud_tile_ids[0]] * BG_W
    for i in range(4):
        x = 1 + i * 7
        hud_map[x] = hud_tile_ids[11 + i]
        hud_map[x + 2] = hud_tile_ids[1]
        hud_map[x + 3] = hud_tile_ids[1]
    logical_map = arena_map + hud_map

    # Global exact 8-pixel-row dictionary.  Row IDs fit in 12 bits.
    rows = []
    row_ids = {}
    tile_row_ids = []
    for tile in logical_tiles:
        ids = []
        for y in range(8):
            row = tile[y * 8:(y + 1) * 8]
            rid = row_ids.get(row)
            if rid is None:
                rid = len(rows)
                row_ids[row] = rid
                rows.append(row)
            ids.append(rid)
        tile_row_ids.extend(ids)

    if len(rows) >= 4096:
        raise SystemExit(f"row dictionary unexpectedly large: {len(rows)}")
    if len(logical_tiles) >= 1024:
        raise SystemExit(f"logical exact tile dictionary unexpectedly large: {len(logical_tiles)}")

    packed_map = _pack_fixed_bits(logical_map, 10)
    packed_rows = _pack_fixed_bits(tile_row_ids, 12)
    if _unpack_fixed_bits(packed_map, len(logical_map), 10) != logical_map:
        raise AssertionError("10-bit tile map pack/unpack mismatch")
    if _unpack_fixed_bits(packed_rows, len(tile_row_ids), 12) != tile_row_ids:
        raise AssertionError("12-bit tile-row pack/unpack mismatch")

    # Original lettering only, at native size, centered on a black title.
    menu_source = Image.open(DATA / "resources" / "pcx" / "menu.pcx").convert("RGB")
    lettering = menu_source.crop((0, 0, 400, 60))
    lettering = lettering.crop(lettering.getbbox())
    scene = Image.new("RGB", (240, 120))
    scene.paste(lettering, ((240-lettering.width)//2, 20))
    menu = Image.new("RGB", (BG_W * 8, BG_H * 8 + 8))
    menu.paste(scene, (0, 0))
    menu_vram = bytearray()
    for y in range(menu.height):
        for x in range(0, menu.width, 8):
            row = bytes(rgb332(*menu.getpixel((x + k, y))) for k in range(8))
            rid = row_ids.get(row)
            if rid is None:
                rid = len(rows)
                row_ids[row] = rid
                rows.append(row)
            menu_vram += (rid * 8).to_bytes(2, "little")
    (DATA / "mode18_menu_vram.bin").write_bytes(menu_vram)
    (ROOT / "previews" / "original-title.png").parent.mkdir(exist_ok=True)
    menu.crop((0, 0, 240, 160)).save(ROOT / "previews" / "original-title.png")
    row_pixels = b"".join(rows)

    source_lines = BG_H * 8 + 8
    text = f"""/* Auto-generated active lossless RGB332 Mode-18 background.
 * Source: data/resources/png/bg.png (352x256) plus the 8-line horizontal HUD.
 * Flash holds unique 8-pixel rows plus compact 10-bit tile-map and 12-bit
 * tile-row metadata. SPI RAM is expanded to scanline-major 16-bit pointers.
 */
#define JNB_EXACT_BG_WIDTH {BG_W}
#define JNB_EXACT_BG_HEIGHT {BG_H}
#define JNB_EXACT_BG_TILE_COUNT {len(arena_tiles)}
#define JNB_EXACT_LOGICAL_TILE_COUNT {len(logical_tiles)}
#define JNB_EXACT_BG_ROW_COUNT {len(rows)}
#define JNB_EXACT_SOURCE_LINES {source_lines}
#define JNB_EXACT_ROW_VRAM_BYTES {BG_W * source_lines * 2}
#define JNB_EXACT_RAW_PIXELS_BYTES {BG_W * 8 * source_lines}
#define JNB_EXACT_TILEMAP_CELLS {len(logical_map)}
#define JNB_EXACT_TILEMAP_PACKED_BYTES {len(packed_map)}
#define JNB_EXACT_TILEROW_COUNT {len(tile_row_ids)}
#define JNB_EXACT_TILEROW_PACKED_BYTES {len(packed_rows)}

__attribute__((aligned(8))) const unsigned char jnb_exact_row_pixels[JNB_EXACT_BG_ROW_COUNT*8] PROGMEM = {{
{emit8(row_pixels)}
}};

/* 10-bit logical tile IDs for 44x33 cells (32 arena rows + one HUD row). */
const unsigned char jnb_exact_tilemap_packed[JNB_EXACT_TILEMAP_PACKED_BYTES] PROGMEM = {{
{emit8(packed_map)}
}};

/* 12-bit row IDs, eight entries per logical 8x8 tile. */
const unsigned char jnb_exact_tilerows_packed[JNB_EXACT_TILEROW_PACKED_BYTES] PROGMEM = {{
{emit8(packed_rows)}
}};

/* Spring board: logical tile IDs for frames 0..5, 3x2 cells row-major,
 * top-left cell ({SPRING_TX},{SPRING_TY}).  Frame 5 is the resting frame. */
#define JNB_SPRING_TX {SPRING_TX}
#define JNB_SPRING_TY {SPRING_TY}
#define JNB_SPRING_CELLS_W 3
#define JNB_SPRING_CELLS_H 2
const unsigned short jnb_spring_tile_ids[6*6] PROGMEM = {{
{emit16([v for f in spring_ids for v in f])}
}};

/* Logical tile IDs of the HUD digits 0..9 (rows via jnb_exact_tilerows). */
const unsigned short jnb_exact_hud_digit_tiles[10] PROGMEM = {{
{emit16([hud_tile_ids[1 + n] for n in range(10)])}
}};
"""
    (DATA / "mode18_exact_bg.inc").write_text(text, encoding="utf-8")

    # Host/reference artifacts use offsets rather than linked absolute flash
    # addresses. The runtime cold-start expander adds jnb_exact_row_pixels.
    row_vram = bytearray()
    raw = bytearray()
    for sy in range(source_lines):
        ty, ry = divmod(sy, 8)
        for tx in range(BG_W):
            tid = logical_map[ty * BG_W + tx]
            rid = tile_row_ids[tid * 8 + ry]
            off = rid * 8
            row_vram += bytes((off & 0xff, (off >> 8) & 0xff))
            raw += rows[rid]
    (DATA / "mode18_row_vram.bin").write_bytes(row_vram)
    (DATA / "mode18_exact_tilemap.bin").write_bytes(bytes().join(
        int(v).to_bytes(2, "little") for v in logical_map
    ))
    (DATA / "mode18_exact_tilerows.bin").write_bytes(bytes().join(
        int(v).to_bytes(2, "little") for v in tile_row_ids
    ))

def main():
    build_background()
    build_sprites()
    build_exact_row_dictionary()
    # Nonzero original mask pixels are scenery drawn above the rabbits.
    # The PC image has a 48-pixel sidebar; only the 352-pixel arena is used.
    mask = Image.open(DATA / "resources" / "pcx" / "mask.pcx")
    foreground = bytes(sum((mask.getpixel((x+k, y)) != 0) << (7-k)
                           for k in range(8))
                       for y in range(256) for x in range(0, 352, 8))
    (DATA / "mode18_foreground.bin").write_bytes(foreground)
    # Each 32x8 cell records occupancy in itself and the cell to its right.
    # Any <=16-pixel mask span starting here is covered by those two cells.
    # Keep the two bits separate so tests can synthesize sparse mask fixtures.
    cells = [any(foreground[yy*44+xx]
                 for yy in range(y, y+8) for xx in range(x, min(x+4, 44)))
             for y in range(0, 256, 8) for x in range(0, 44, 4)]
    presence = [int(cells[i]) | (2*int(cells[i+1]) if i % 11 < 10 else 0)
                for i in range(len(cells))]
    (DATA / "mode18_foreground_presence.inc").write_text(
        "/* Generated conservative 32x8 foreground presence; flash only. */\n"
        "const uint8_t jnb_foreground_presence[352] PROGMEM = {\n" +
        "".join("    " + ",".join(str(v) for v in presence[i:i+22]) + ",\n"
                for i in range(0, len(presence), 22)) + "};\n")
    print("generated Mode-3 assets, Mode-18 rabbits/HUD, and active exact row-VRAM background")


if __name__ == "__main__":
    main()
