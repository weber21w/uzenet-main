#!/usr/bin/env python3
"""Generate MegaBomber's pre-baked 2,560-byte Bootloader 6 custom loading screen.

Reads data/graphics/loading.png (exact 96x13 "LOADING" pixel banner + per-scanline
gold/white/brown palette) and data/graphics/sprites.png (crisp 16x16 full-color
White Bomberman sprite for BL6's icon_buf) and produces:
  - data/BL6LOAD.DAT     : 2,560 B (5 sectors) direct SPI RAM payload for 0x1F400..0x1FDFF
  - data/bl6_loading.inc : C constants for BootFsArmBl6Loading()
  - optional --preview PNG showing exact BL6 Mode-0 raster output (228x192).
"""
from pathlib import Path
import argparse, re
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
BL6_BAR_H = Path("/home/datastream/dev/uzenet-main/client-programs/Bootloader6/include/uzenet_bar.h")

COLS = 38
ROWS = 24
BAR_ROW = 10
BAR_COL = 11
BAR_CELLS = 16
STAGE_ROW = 15
ICON_Y = 16
HIDDEN = 200

GLYPH_MATCH = 111
GLYPH_FILL  = 112
GLYPH_EMPTY = 113
GLYPH_HALF  = 114
GLYPH_CAP_L = 96
GLYPH_CAP_R = 97
GLYPH_LOAD_BASE = 64


def rgb_to_rgb332(rgb):
    r, g, b = rgb[:3]
    return ((round(b * 3 / 255) & 3) << 6) | ((round(g * 7 / 255) & 7) << 3) | (round(r * 7 / 255) & 7)


def rgb332_to_rgb(c):
    r = (c & 7) * 255 // 7
    g = ((c >> 3) & 7) * 255 // 7
    b = ((c >> 6) & 3) * 255 // 3
    return (r, g, b)


def load_bl6_ascii_font():
    """Extract the 7x95 6x8 ASCII font (' '..'~') from Bootloader6 uzenet_bar.h."""
    src = BL6_BAR_H.read_text()
    m = re.search(r"uzenet_bar_font_6x8\[[^\]]+\]\s+PROGMEM\s*=\s*\{([^}]+)\}", src, re.S)
    assert m, "Failed to parse uzenet_bar_font_6x8"
    vals = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]+", m.group(1))]
    assert len(vals) == 7 * 95
    return vals


def build_payload(loading_png: Path, sprites_png: Path):
    # Direct image of AVR SRAM 0x0100..0x0AFF (2,560 bytes):
    #   0x0000..0x03FF (1024 B): ram_font (8 rows x 128 glyphs)
    #   0x0400..0x078F  (912 B): vram (38 x 24)
    #   0x0790..0x084F  (192 B): linecol (per-scanline (fg<<4)|bg)
    #   0x0850..0x085F   (16 B): pal_fg
    #   0x0860..0x086F   (16 B): pal_bg
    #   0x0870..0x087F   (16 B): ui_ctrl
    #   0x0880..0x08FF  (128 B): reserved pad
    #   0x0900..0x09FF  (256 B): icon_buf (16x16 RGB332)
    buf = bytearray(2560)
    OFF_FONT    = 0x0000
    OFF_VRAM    = 0x0400
    OFF_LINECOL = 0x0790
    OFF_PAL_FG  = 0x0850
    OFF_PAL_BG  = 0x0860
    OFF_UICTRL  = 0x0870
    OFF_ICON    = 0x0900

    def set_glyph(g, rows8):
        for r in range(8):
            buf[OFF_FONT + r * 128 + g] = rows8[r] & 0xFC

    def put_text(row, col, s):
        for i, ch in enumerate(s):
            if col + i < COLS:
                c = ord(ch)
                buf[OFF_VRAM + row * COLS + col + i] = (c - 32) if 32 <= c <= 95 else 0

    def set_linecol(y, count, fg_slot, bg_slot=0):
        packed = ((fg_slot & 0xF) << 4) | (bg_slot & 0xF)
        for yy in range(y, min(192, y + count)):
            buf[OFF_LINECOL + yy] = packed

    # 1. Load uppercase/digits ASCII font (' '..'_', glyphs 0..63)
    font7x95 = load_bl6_ascii_font()
    for r in range(7):
        for g in range(64):
            buf[OFF_FONT + r * 128 + g] = font7x95[r * 95 + g] & 0xFC

    # 2. Extract exact pixel-for-pixel "LOADING" banner from loading.png
    #    Source box: x=3..98 (96 px = 16 cells of 6 px), y=10..22 (13 px)
    #    Placed into rows 11..12 (y=88..103), shifted down by 2 px -> y=90..102!
    lim = Image.open(loading_png).convert("RGB")
    glyph_map = {}
    next_g = GLYPH_LOAD_BASE
    for tr in range(2):
        for tc in range(16):
            rows8 = []
            for pr in range(8):
                sy = 8 + tr * 8 + pr  # pr=2 on tr=0 -> sy=10; pr=6 on tr=1 -> sy=22
                bits = 0
                for px in range(6):
                    sx = 3 + tc * 6 + px
                    if 10 <= sy <= 22 and sx < 99:
                        c = rgb_to_rgb332(lim.getpixel((sx, sy)))
                        # Filter dark JPEG compression speck (0x01)
                        if c not in (0x00, 0x01):
                            bits |= 1 << (7 - px)
                rows8.append(bits)
            key = tuple(rows8)
            if key == (0,) * 8:
                g = 0
            elif key in glyph_map:
                g = glyph_map[key]
            else:
                assert next_g < GLYPH_CAP_L, f"Too many LOADING glyphs ({next_g})"
                g = next_g
                glyph_map[key] = g
                set_glyph(g, rows8)
                next_g += 1
            buf[OFF_VRAM + (BAR_ROW + 1 + tr) * COLS + BAR_COL + tc] = g

    # 3. Progress bar glyphs (row 10, cols 11..26) + crisp endcaps (cols 10 & 27)
    #    Row 0 and Row 7 use white FG (slot 0) -> crisp white top/bottom rails.
    #    Rows 1..6 use bright red FG (slot 3) -> authentic loadingbar.png fill!
    set_glyph(GLYPH_MATCH, [0xFC, 0xA8, 0xA8, 0xA8, 0xA8, 0xA8, 0xA8, 0xFC])
    set_glyph(GLYPH_FILL,  [0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC])
    set_glyph(GLYPH_EMPTY, [0xFC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFC])
    set_glyph(GLYPH_HALF,  [0xFC, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xFC])
    # Endcaps: 1px vertical rail right next to bar
    set_glyph(GLYPH_CAP_L, [0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04])
    set_glyph(GLYPH_CAP_R, [0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80])
    buf[OFF_VRAM + BAR_ROW * COLS + (BAR_COL - 1)] = GLYPH_CAP_L
    buf[OFF_VRAM + BAR_ROW * COLS + (BAR_COL + BAR_CELLS)] = GLYPH_CAP_R
    for i in range(BAR_CELLS):
        buf[OFF_VRAM + BAR_ROW * COLS + BAR_COL + i] = GLYPH_EMPTY

    # 4. Palette slots (all BG = 0x00 black)
    pal_fg = [
        0xFF,  # 0: Pure White
        0x2F,  # 1: Gold-Yellow (exact loading.png)
        0x1E,  # 2: Warm Orange-Brown (exact loading.png)
        0x07,  # 3: Bright Red (exact loadingbar.png)
        0xEA,  # 4: Sky Blue (Bomberman accent)
        0xAD,  # 5: Soft Silver
    ]
    for i, c in enumerate(pal_fg):
        buf[OFF_PAL_FG + i] = c
        buf[OFF_PAL_BG + i] = 0x00

    # 5. Header text (rows 2..3, cols 4..37 next to 16x16 Bomberman icon at cols 0..3)
    put_text(2, 4, "MEGA BOMBER")
    put_text(3, 4, "COPROCESSOR EDITION")
    # Gold/white/gold/brown gradient on row 2 ("MEGA BOMBER")
    set_linecol(16, 2, 1, 0)
    set_linecol(18, 2, 0, 0)
    set_linecol(20, 2, 1, 0)
    set_linecol(22, 2, 2, 0)
    # Sky blue on row 3 ("COPROCESSOR EDITION")
    set_linecol(24, 8, 4, 0)

    # Progress bar row 10 (y=80..87): white top/bottom rails + bright red fill
    set_linecol(80, 1, 0, 0)
    set_linecol(81, 6, 3, 0)
    set_linecol(87, 1, 0, 0)

    # "LOADING" banner rows 11..12 (y=88..103): exact loading.png scanline gradient
    set_linecol(88, 5, 1, 0)   # y=90..92 gold
    set_linecol(93, 3, 0, 0)   # y=93..95 white highlight
    set_linecol(96, 3, 1, 0)   # y=96..98 gold
    set_linecol(99, 5, 2, 0)   # y=99..102 orange-brown

    # Dynamic target stage name on row 15 (y=120..127): crisp white
    set_linecol(STAGE_ROW * 8, 8, 0, 0)

    # 6. Full-color 16x16 RGB332 White Bomberman icon from sprites.png (row 1 col 0)
    #    Take top 15 px of standing White Bomberman (x=0..15, y=24..38 -> antenna, helmet,
    #    visor, yellow face, eyes, collar) + 1 px bottom margin, with magenta -> black (0x00).
    sim = Image.open(sprites_png).convert("RGB")
    mag = sim.getpixel((127, 0))
    for y in range(16):
        for x in range(16):
            # Sample standing White Bomberman head/torso (y=24..39, x=0..15)
            px = sim.getpixel((x, 24 + y))
            buf[OFF_ICON + y * 16 + x] = 0x00 if px == mag else rgb_to_rgb332(px)

    # 7. ui_ctrl[16]
    ui_ctrl = [
        ICON_Y,   # +0 icon_y
        1,        # +1 cur_col_p1
        HIDDEN,   # +2 hl_line
        0,        # +3 hl_color
        0,        # +4 video_flags (text mode)
        0,        # +5 prog_val
        0,        # +6 audio_wr_pair
        HIDDEN,   # +7 cur_y
        BAR_ROW,  # +8 bar_row
        BAR_COL,  # +9 bar_col
        BAR_CELLS,# +10 bar_cells
        0,        # +11 bar_flags (smooth half-step + matched/written)
        0,        # +12 hold_frames (instant boot)
        0, 0, 0,
    ]
    buf[OFF_UICTRL:OFF_UICTRL + 16] = bytes(ui_ctrl)

    print(f"BL6 loading payload: {len(buf)} B, unique LOADING glyphs: {next_g - GLYPH_LOAD_BASE}")
    return bytes(buf)


def render_preview(buf: bytes, out_png: Path, stage_name="FACTORY FLOOR", match_cells=5, fill_cells=5):
    """Exact software simulation of Bootloader 6 videoMode0_thin.s (228x192)."""
    b = bytearray(buf)
    # Inject dynamic stage name + sample progress state
    col = (COLS - len(stage_name)) // 2
    for i, ch in enumerate(stage_name):
        b[0x0400 + STAGE_ROW * COLS + col + i] = ord(ch) - 32
    for i in range(BAR_CELLS):
        if i < match_cells:
            g = GLYPH_MATCH
        elif i < match_cells + fill_cells:
            g = GLYPH_FILL
        elif i == match_cells + fill_cells:
            g = GLYPH_HALF
        else:
            g = GLYPH_EMPTY
        b[0x0400 + BAR_ROW * COLS + BAR_COL + i] = g

    im = Image.new("RGB", (COLS * 6, ROWS * 8))
    px = im.load()
    icon_y = b[0x0870]
    for y in range(192):
        lc = b[0x0790 + y]
        fg = rgb332_to_rgb(b[0x0850 + (lc >> 4)])
        bg = rgb332_to_rgb(b[0x0860 + (lc & 0xF)])
        row = y >> 3
        pr = y & 7
        for col_i in range(COLS):
            g = b[0x0400 + row * COLS + col_i]
            bits = b[pr * 128 + g]
            for bit in range(6):
                x = col_i * 6 + bit
                px[x, y] = fg if (bits & (1 << (7 - bit))) else bg
        if icon_y <= 176 and icon_y <= y < icon_y + 16:
            iy = y - icon_y
            for x in range(16):
                px[x, y] = rgb332_to_rgb(b[0x0900 + iy * 16 + x])
            for x in range(16, 24):
                px[x, y] = bg
    im.resize((COLS * 6 * 2, ROWS * 8 * 2), Image.NEAREST).save(out_png)
    print(f"Wrote preview: {out_png}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--loading", type=Path, default=ROOT / "data/graphics/loading.png")
    ap.add_argument("--sprites", type=Path, default=ROOT / "data/graphics/sprites.png")
    ap.add_argument("--out-dat", type=Path, default=ROOT / "data/BL6LOAD.DAT")
    ap.add_argument("--out-inc", type=Path, default=ROOT / "data/bl6_loading.inc")
    ap.add_argument("--preview", type=Path, default=None)
    a = ap.parse_args()

    payload = build_payload(a.loading, a.sprites)
    assert len(payload) == 2560
    a.out_dat.write_bytes(payload)
    a.out_inc.write_text(
        "/* Generated by tools/build_bl6_loading.py — do not edit by hand. */\n"
        "#ifndef MEGABOMBER_BL6_LOADING_INC\n"
        "#define MEGABOMBER_BL6_LOADING_INC\n"
        "#define MB_BL6_LOAD_SECTORS     5U\n"
        "#define MB_BL6_LOAD_SPI_ADDR    0xF400U /* Bank 1: 0x1F400..0x1FDFF */\n"
        "#define MB_BL6_VRAM_SPI_ADDR    0xF800U /* Bank 1: 0x1F800..0x1FB8F */\n"
        "#define MB_BL6_HDR_SPI_ADDR     0xFF00U /* Bank 1: 0x1FF00..0x1FF04 */\n"
        f"#define MB_BL6_BAR_ROW          {BAR_ROW}U\n"
        f"#define MB_BL6_BAR_COL          {BAR_COL}U\n"
        f"#define MB_BL6_BAR_CELLS        {BAR_CELLS}U\n"
        f"#define MB_BL6_STAGE_ROW        {STAGE_ROW}U\n"
        "#endif\n"
    )
    if a.preview:
        render_preview(payload, a.preview)


if __name__ == "__main__":
    main()
