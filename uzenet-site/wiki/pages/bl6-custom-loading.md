# Bootloader 6 Custom Loading Screen & Graphics Guide

**Bootloader 6 (BL6)** lets any Uzebox game with **128 KiB SPI RAM** supply a completely custom loading screen whenever it chain-loads another `.UZE` ROM via BootLib's `Bootld_Request()` — including custom text above or below the bar, custom fonts/tiles, 16-color per-scanline gradients, an 8-line highlight band, a full-color `16×16` RGB332 icon/logo, custom progress-bar geometry and glyphs (with distinct **matched vs. written** sector rendering), a **4-frame animated leading tip**, and an optional **skippable post-flash hold**.

Everything is driven through a single one-shot **SPI RAM mailbox** (`'B','S'` at `0x1FF00` + `2,560 B` display snapshot at `0x1F400..0x1FDFF`) and is safely ignored on consoles without SPI RAM or on Bootloader 5.

> [!TIP]
> Drop-in header: [uzenet_bar.h](include/uzenet_bar.h) provides ready-to-use inline C helpers plus an optional 95-glyph `6×8` ASCII font. You can also write the SPI RAM layout directly (zero header overhead — see [Raw SPI RAM Publishing](#7-raw-spi-ram-publishing-zero-flash-font-overhead)).

---

## 1. How It Works (Architecture & Lifecycle)

When your game calls BootLib's `Bootld_Request(&sd)`:

1. Bootloader 6 enters `main_bootld_req_bypass` ([bl6_thin_boot.s](bl6_thin_boot.s#L180-L234)), mounts the selected FAT cluster, reads the 512-byte `.UZE` header, and determines the program page count (`1..120` 512-byte sectors).
2. BL6 sets default progress-bar geometry (`row 11, col 3, 32 cells`) and calls `prog_check_spiram_bar`.
3. `prog_check_spiram_bar` deselects SD (`PD6` high), puts SPI RAM (`PA4`) into sequential mode (`WRMR 0x01, 0x40`), and reads the 5-byte header at **`0x1FF00`**:
   - If bytes `0..1` are `'B','S'` and `bar_row < 24`, `bar_cells ∈ [1..38]`, `bar_col + bar_cells <= 38`, BL6 streams **`2,560 B`** from SPI RAM **`0x1F400..0x1FDFF`** directly into AVR internal SRAM **`0x0100..0x0AFF`**.
   - BL6 forces `ui_ctrl[4] = 0` (text mode) and `ui_ctrl[7] = 200` (mouse cursor hidden), locks in your validated `bar_row`, `bar_col`, and `bar_cells`, and **atomically clears `0x1FF00..0x1FF01` to `0x00, 0x00`** (one-shot consumption).
   - If no SPI RAM is present (floating `0x00`/`0xFF`), or the magic/bounds are invalid, BL6 silently falls back to its clean default white-on-black bar.
4. For every 512-byte sector of the `.UZE` file, BL6 compares the target flash pages against SD, only writes pages that differ, and calls `prog_draw_bar` to update your bar cells in VRAM.
5. After the last sector finishes, if `ui_ctrl[12]` (`hold_frames`) is non-zero (`1..255`), BL6 waits up to `hold_frames` VSYNCs (~16.7 ms each, max ~4.25 s) and immediately boots on any joypad button or PS/2 key press.
6. BL6 disables interrupts/UART/Timer2 and jumps to `0x0000` to start the newly loaded ROM.

> [!IMPORTANT]
> **Which launch paths read the `'B','S'` mailbox?**
> - **BootLib `Bootld_Request(&sd)`**: **YES** — always checks `0x1FF00` and displays your custom loading screen.
> - **ESP8266-driven launches (`AT+UNBOOT` / BL6 Menu / Online Download)**: **NO** — the ESP8266 pre-renders its own themed flashing modal (`ui_ctrl[4]` bit 1) using the user's BL6 theme (which your shell can customize via `AT+UNTHEME=<fg>,<bg>,<accent>`).

---

## 2. Display Hardware Spec (BL6 Thin-Client Mode 0)

Your loading screen runs on Bootloader 6's seamless `6×8` RAM-font Mode 0 rasterizer ([videoMode0_thin.s](kernel/videoMode0/videoMode0_thin.s)):

| Property | Value |
|---|---|
| Resolution | **228 × 192 pixels** (`6` cycles/pixel, zero forced horizontal or vertical gaps) |
| Character Grid | **38 columns × 24 rows** (`912` VRAM cells) |
| Font | **128 glyphs × `6×8` pixels** in AVR SRAM (`1,024 B`, row-interleaved) |
| Color Format | Standard Uzebox **RGB332**: `BBGGGRRR` (`bits 2..0 = Red`, `bits 5..3 = Green`, `bits 7..6 = Blue`) |
| Per-Scanline Palettes | **16 FG slots + 16 BG slots** (`pal_fg[16]`, `pal_bg[16]`), selectable independently on **every single scanline** (`0..191`) via `linecol[192]` |
| Highlight Band | Optional **8-scanline** color override at `y = hl_line .. hl_line + 7` using `hl_color = (fg_slot << 4) \| bg_slot` |
| Full-Color Icon/Logo | Optional **`16×16` RGB332 sprite** (`icon_buf[256]`) overlaid on columns `0..3` at scanlines `icon_y .. icon_y + 15` |

### RGB332 Quick Reference
```c
#define RGB332(r3, g3, b2) \
    ((uint8_t)(((r3) & 0x07u) | (((g3) & 0x07u) << 3) | (((b2) & 0x03u) << 6)))

/* Common colors:
 * 0x00 = Black        0xFF = White        0x07 = Bright Red   0x38 = Bright Green
 * 0xC0 = Bright Blue  0x3F = Yellow       0xF8 = Cyan         0xC7 = Magenta
 * 0x1F = Orange       0x80 = Dark Blue    0x52 = Mid Gray     0xAD = Light Gray */
```

### Row-Interleaved `ram_font[1024]` Encoding
Unlike sequential 8-bytes-per-glyph fonts, BL6 stores all 128 glyphs for scanline row 0 first, then all 128 glyphs for row 1, etc. This allows a 2-cycle SRAM fetch inside the `6 cy/px` scanline loop:

- **Byte offset** of glyph `g` (`0..127`) at pixel row `r` (`0..7`):
  `offset = (r * 128) + g`
- **Bit mapping** within each byte (left-to-right):
  - Bit `7` = pixel `x = 0` (leftmost)
  - Bit `6` = pixel `x = 1`
  - Bit `5` = pixel `x = 2`
  - Bit `4` = pixel `x = 3`
  - Bit `3` = pixel `x = 4`
  - Bit `2` = pixel `x = 5` (rightmost)
  - Bits `1..0` = unused (leave `0`; e.g., solid 6-pixel row = `0xFC`)
- Because there is **zero forced gap** between adjacent `6×8` tiles, adjacent glyphs join seamlessly — ideal for box borders, multi-tile banners, and continuous progress bars!

### `16×16` Full-RGB332 Icon Geometry
When `icon_y <= 176` (use `200` / `UZENET_BAR_HIDDEN` to hide):
- The `256`-byte `icon_buf` is drawn row-by-row (`16` pixels wide × `16` scanlines tall, raw RGB332 bytes) on scanlines `y = icon_y .. icon_y + 15`.
- Horizontally, the icon occupies the left `16` pixels of columns `0..3` (`24` pixels total), followed by an `8`-pixel background-colored gap before text resumes at **column `4`** (`34` text columns `4..37` remain active on those 16 scanlines!).
- Keep your logo/emblem on the left (`cols 0..3`), and start title text on those rows at column `4` or `5`.

---

## 3. Exact SPI RAM Mailbox Memory Map

The mailbox occupies the **top 3 KiB of 128 KiB SPI RAM** (`0x1F400..0x1FFFF`):

| SPI RAM Address | AVR SRAM Target | Size | Contents |
|---|---|---:|---|
| `0x1F400..0x1F7FF` | `0x0100..0x04FF` | `1,024 B` | `ram_font[1024]` — `8 rows × 128 glyphs` (row-interleaved, bits `7..2`) |
| `0x1F800..0x1FB8F` | `0x0500..0x088F` | `912 B` | `vram[912]` — `38 × 24` glyph indices (`0..127`) |
| `0x1FB90..0x1FC4F` | `0x0890..0x094F` | `192 B` | `linecol[192]` — per-scanline `(fg_slot << 4) \| bg_slot` |
| `0x1FC50..0x1FC5F` | `0x0950..0x095F` | `16 B` | `pal_fg[16]` — 16 RGB332 foreground colors |
| `0x1FC60..0x1FC6F` | `0x0960..0x096F` | `16 B` | `pal_bg[16]` — 16 RGB332 background colors |
| `0x1FC70..0x1FC7F` | `0x0970..0x097F` | `16 B` | `ui_ctrl[16]` — control block (see table below) |
| `0x1FC80..0x1FCFF` | `0x0980..0x09FF` | `128 B` | Reserved padding (zero-fill) |
| `0x1FD00..0x1FDFF` | `0x0A00..0x0AFF` | `256 B` | `icon_buf[256]` — `16 × 16` raw RGB332 icon/logo |
| `0x1FE00..0x1FEFF` | *(not copied)* | `256 B` | Unused |
| **`0x1FF00..0x1FF04`** | *(validated)* | **`5 B`** | **Atomic Header**: `'B'`, `'S'`, `bar_row`, `bar_col`, `bar_cells` |

### `ui_ctrl[16]` Control Block (`0x1FC70..0x1FC7F`)

| Offset | Field | Valid Values | Notes |
|---:|---|---|---|
| `+0` | `icon_y` | `0..176`, or `200` (hidden) | Top scanline of `16×16` RGB332 `icon_buf` |
| `+1` | `cur_col_p1` | `1` | Set to `1` (cursor is forced hidden during flash) |
| `+2` | `hl_line` | `0..184`, or `200` (hidden) | Top scanline of optional 8-scanline highlight bar |
| `+3` | `hl_color` | `(fg << 4) \| bg` | Palette pair for scanlines `[hl_line, hl_line + 7]` |
| `+4` | `video_flags` | `0` | Forced to `0` (text mode) by BL6 |
| `+5` | `prog_val` | `0` | Unused in text progress mode |
| `+6` | `audio_wr_pair` | `0` | Unused during SD flash |
| `+7` | `cur_y` | `200` | Forced to `200` (hidden) by BL6 |
| `+8` | `bar_row` | `0..23` | Overwritten from header byte `+2` |
| `+9` | `bar_col` | `0..37` | Overwritten from header byte `+3` |
| `+10` | `bar_cells` | `1..38` | Overwritten from header byte `+4` (`col + cells <= 38`) |
| `+11` | `bar_flags` | `0` or `0x01` | Bit 0 = `UZENET_BAR_FLAG_ANIM_TIP` (4-frame animated leading tip) |
| `+12` | `hold_frames` | `0..255` | Post-flash hold duration in 60 Hz frames (`0` = instant boot, `120` = ~2 s, skippable) |
| `+13..15` | *(reserved)* | `0` | Keep zeroed |

### Header Validation (`0x1FF00..0x1FF04`)
BL6 accepts the mailbox **only** if all 5 checks pass:
1. `hdr[0] == 'B'` (`0x42`)
2. `hdr[1] == 'S'` (`0x53`)
3. `hdr[2] < 24` (`bar_row`)
4. `hdr[4] >= 1` (`bar_cells`)
5. `hdr[3] + hdr[4] <= 38` (no unsigned 8-bit overflow; bar stays on a single row)

Always write `0x00, 0x00` to `0x1FF00` **before** populating `0x1F400`, and write the 5-byte `'B','S'` header **last** so an interrupted write can never leave a corrupt screen armed.

---

## 4. Progress Bar Glyphs, Matched-vs-Written & Animated Tip

BL6 updates VRAM cells `vram[bar_row * 38 + bar_col .. + bar_cells - 1]` using reserved glyph slots **`111..118`** in `ram_font` (leaving glyphs `0..110` and `119..127` completely free for your ASCII text, icons, borders, and pixel art!):

| Glyph | Macro (`uzenet_bar.h`) | Role | Default Look (rows `1..6`) |
|---:|---|---|---|
| **`111`** | `UZENET_BAR_GLYPH_MATCH` | Completed cell where **every** sector already matched flash (`BL_BAR_MATCH=1`, default ON) | Top/bottom rails (`0xFC`) + alternating vertical stripes (`0xA8`) |
| **`112`** | `UZENET_BAR_GLYPH_FILL` | Completed cell where ≥ 1 flash page was **written** (or all completed cells if `BL_BAR_MATCH=0`) | Solid `6×6` block (`0xFC`) |
| **`113`** | `UZENET_BAR_GLYPH_EMPTY` | Unreached cell | Top/bottom rails (`0xFC`), hollow center (`0x00`) |
| **`114`** | `UZENET_BAR_GLYPH_HALF` | Half-completed leading cell (when `UZENET_BAR_FLAG_ANIM_TIP` is `0`) | Top/bottom rails (`0xFC`), left 3 px filled (`0xE0`) |
| **`115..118`** | `UZENET_BAR_GLYPH_TIP0 + 0..3` | **4-frame animated leading tip** (when `UZENET_BAR_FLAG_ANIM_TIP` is `1`) | Game-defined (cycles `115 + (sector & 3)` while flashing) |

### Designing Glyph `111` (Matched) vs. Glyph `112` (Written)
Because BL6 defaults to `BL_BAR_MATCH=1`, fast re-flashes (or chain-loading a ROM whose lower pages already match) render **glyph `111`** for untouched cells and **glyph `112`** for newly flashed cells:
- If you want to **show** the difference (recommended — players immediately see flash wear being skipped), make glyph `111` a lighter pattern (checkerboard `0xA8`/`0x54`, hollow box, dotted fill, or thin rails) and glyph `112` a bold solid fill.
- If you want **both** matched and written cells to look identical (e.g., for an art-directed RPG gauge), simply upload the same 8-byte pattern to **both** `UZENET_BAR_GLYPH_MATCH (111)` and `UZENET_BAR_GLYPH_FILL (112)`.

> [!NOTE]
> Notice that `UzenetLoadingBarGlyphs(filled, half, empty)` in `uzenet_bar.h` sets glyphs `112`, `114`, and `113`, leaving glyph `111` at its default striped-rail pattern unless you also call `UzenetLoadingSetGlyph(UZENET_BAR_GLYPH_MATCH, my_match_glyph)`.

### Smooth Half-Step vs. 4-Frame Animated Tip
- **Standard Smooth Mode (`bar_flags = 0`)**: Each cell has 2 horizontal fill states (`HALF` = glyph `114`, then `FILL`/`MATCH` = glyph `112`/`111`), giving `2 × bar_cells` smooth steps (up to **76 steps** across 38 columns).
- **Animated Tip Mode (`bar_flags = UZENET_BAR_FLAG_ANIM_TIP`)**: While flashing (`sector < total_sectors`), BL6 keeps a leading-edge glyph active ahead of the completed cells and advances its frame every sector: `glyph = 115 + (sector & 3)`. Think Pac-Man chomping pellets, a burning fuse spark, a running MegaBomber character, a spinning propeller, or a pulsing plasma head! Once the final sector finishes (`sector == total_sectors`), the tip disappears and the entire bar completes cleanly.

---

## 5. `uzenet_bar.h` C API Reference

Include `client-programs/Bootloader6/include/uzenet_bar.h` (all functions are `static inline`; the `665 B` `PROGMEM` ASCII font is only linked if you call `UzenetLoadingLoadDefaultFont()`).

| Function | Purpose |
|---|---|
| `UzenetLoadingBegin(uint8_t bg_color)` | Initializes SPI (`fCPU/8`, SD deselected, SPI RAM sequential mode), invalidates `0x1FF00`, zeros all `2,560 B` at `0x1F400`, sets `pal[0]` to white-on-`bg_color`, hides icon/highlight/cursor, and uploads default bar glyphs `111..114`. **Always call first.** |
| `UzenetLoadingLoadDefaultFont(void)` | Uploads the crisp built-in 95-glyph `6×8` ASCII font (`' '..'~'` → glyphs `0..94`). |
| `UzenetLoadingSetGlyph(uint8_t glyph, const uint8_t rows[8])` | Uploads one custom `6×8` glyph (bits `7..2` per row) to slot `0..127`. Great for custom tile art, frames, logos, or glyph `111` (matched). |
| `UzenetLoadingSetPalette(uint8_t slot, uint8_t fg, uint8_t bg)` | Sets RGB332 `fg` and `bg` colors for palette slot `0..15`. |
| `UzenetLoadingSetLineColor(uint8_t y, uint8_t count, uint8_t fg_slot, uint8_t bg_slot)` | Assigns `(fg_slot, bg_slot)` to individual scanlines `[y, y + count)` (`y` in `0..191`) — enables smooth per-scanline color gradients! |
| `UzenetLoadingSetRowColor(uint8_t row, uint8_t fg_slot, uint8_t bg_slot)` | Convenience wrapper coloring all 8 scanlines of text/bar row `0..23`. |
| `UzenetLoadingText(uint8_t row, uint8_t col, const char *str)` | Writes ASCII text at `(row, col)` (maps `' '..'~'` to glyphs `0..94`). |
| `UzenetLoadingTextCentered(uint8_t row, const char *str)` | Centers an ASCII string horizontally on `row` (`0..23`). |
| `UzenetLoadingIcon(const uint8_t rgb332[256])` | Uploads a `16×16` raw RGB332 sprite/logo into `icon_buf`. |
| `UzenetLoadingBarGlyphs(filled, half, empty)` | Overrides bar glyphs `112` (filled), `114` (half), and `113` (empty); pass `NULL` to keep any default. |
| `UzenetLoadingBarAnimTip(const uint8_t frames[4][8])` | Uploads 4 custom `6×8` glyphs to slots `115..118` for `UZENET_BAR_FLAG_ANIM_TIP`. |
| `UzenetLoadingPublish(row, col, cells, icon_y, hl_line, hl_color, bar_flags, hold_frames)` | Writes `ui_ctrl[0..12]` and atomically publishes `'B','S', row, col, cells` at `0x1FF00`. Returns `1` on valid geometry, `0` otherwise. **Call immediately before `Bootld_Request()`.** |

---

## 6. Complete Code Examples

### Example A — Minimal Custom Bar + Message Above It

```c
#include <avr/interrupt.h>
#include "bootlib.h"
#include "uzenet_bar.h"

void chainload_level(sdc_struct_t *sd, uint32_t target_cluster) {
    /* Only publish if your game already detected >= 128 KiB SPI RAM! */
    if (has_128k_spiram) {
        cli(); /* Ensure no video/audio ISR touches SPI during publication */

        UzenetLoadingBegin(0x00);                   /* Black background */
        UzenetLoadingLoadDefaultFont();

        UzenetLoadingSetPalette(0, 0xFF, 0x00);     /* Slot 0: White on Black */
        UzenetLoadingSetPalette(1, 0x3F, 0x00);     /* Slot 1: Yellow on Black */
        UzenetLoadingSetPalette(2, 0xF8, 0x00);     /* Slot 2: Cyan on Black */

        UzenetLoadingSetRowColor(10, 1, 0);         /* Yellow title row */
        UzenetLoadingSetRowColor(12, 2, 0);         /* Cyan progress bar row */
        UzenetLoadingTextCentered(10, "LOADING STAGE 2...");

        /* Bar at row 12, col 3, width 32 cells; no icon/highlight/anim/hold */
        UzenetLoadingPublish(
            12, 3, 32,
            UZENET_BAR_HIDDEN, UZENET_BAR_HIDDEN, 0,
            0, 0
        );
    }

    /* Standard BootLib chainload handoff */
    FS_Select_Cluster(sd, target_cluster);
    Bootld_Request(sd);
}
```

### Example B — Rich Screen: Gradient Bar, `16×16` Logo, Animated Burning Fuse & Skippable Tip

```c
#include <avr/interrupt.h>
#include "bootlib.h"
#include "uzenet_bar.h"

/* Example 16x16 RGB332 icon (fill with your real converted 256-byte sprite) */
extern const uint8_t game_logo_16x16[256] PROGMEM;

/* Custom bar glyphs (bits 7..2 = 6 horizontal pixels) */
static const uint8_t g_filled[8] = { 0x00, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0x00 };
static const uint8_t g_match[8]  = { 0x00, 0xFC, 0xA8, 0x54, 0xA8, 0x54, 0xFC, 0x00 };
static const uint8_t g_empty[8]  = { 0x00, 0x00, 0x00, 0x54, 0xA8, 0x00, 0x00, 0x00 };

/* 4-frame animated spark tip (glyphs 115..118) */
static const uint8_t g_spark[4][8] = {
    { 0x20, 0x50, 0xF8, 0x70, 0xF8, 0x50, 0x20, 0x00 },
    { 0x80, 0x28, 0x70, 0xFC, 0x70, 0x28, 0x08, 0x00 },
    { 0x10, 0xA8, 0x70, 0xF8, 0x70, 0xA8, 0x10, 0x00 },
    { 0x40, 0x90, 0xF8, 0x70, 0xF8, 0x90, 0x04, 0x00 },
};

void launch_with_rich_screen(sdc_struct_t *sd, uint32_t cluster) {
    uint8_t icon_ram[256];
    memcpy_P(icon_ram, game_logo_16x16, 256);

    cli();
    UzenetLoadingBegin(0x40);                       /* Deep navy blue background */
    UzenetLoadingLoadDefaultFont();

    /* Palette slots */
    UzenetLoadingSetPalette(0, 0xFF, 0x40);         /* 0: White on Navy */
    UzenetLoadingSetPalette(1, 0x3F, 0x40);         /* 1: Gold on Navy */
    UzenetLoadingSetPalette(2, 0x1F, 0x40);         /* 2: Orange on Navy */
    UzenetLoadingSetPalette(3, 0x07, 0x40);         /* 3: Red on Navy */
    UzenetLoadingSetPalette(4, 0xF8, 0x00);         /* 4: Cyan on Black (banner) */
    UzenetLoadingSetPalette(5, 0xAD, 0x40);         /* 5: Soft Gray on Navy */

    /* Header text (starts at col 5 because 16x16 icon sits in cols 0..3 at y=16..31) */
    UzenetLoadingIcon(icon_ram);
    UzenetLoadingSetRowColor(2, 1, 0);
    UzenetLoadingSetRowColor(3, 5, 0);
    UzenetLoadingText(2, 5, "MEGA BOMBER DX");
    UzenetLoadingText(3, 5, "ENTERING VOLCANO ARENA...");

    /* Per-scanline fire gradient across the progress bar (row 12 = scanlines 96..103) */
    UzenetLoadingSetLineColor(96, 2, 1, 0);         /* Top 2 px: Gold */
    UzenetLoadingSetLineColor(98, 3, 2, 0);         /* Mid 3 px: Orange */
    UzenetLoadingSetLineColor(101, 3, 3, 0);        /* Bot 3 px: Red */

    /* Custom bar glyphs + 4-frame animated spark tip */
    UzenetLoadingBarGlyphs(g_filled, NULL, g_empty);
    UzenetLoadingSetGlyph(UZENET_BAR_GLYPH_MATCH, g_match);
    UzenetLoadingBarAnimTip(g_spark);

    /* Tip text at bottom with an 8-line highlight banner on row 19 (y = 152) */
    UzenetLoadingTextCentered(19, "TIP: HOLD B TO THROW BOMBS!");
    UzenetLoadingSetRowColor(22, 5, 0);
    UzenetLoadingTextCentered(22, "PRESS ANY BUTTON WHEN READY");

    /* Publish: bar at row 12 col 3 (32 cells), icon @ y=16, highlight @ y=152 (slot 4),
     * animated tip ON, 120-frame (~2.0 s) skippable hold after flashing completes */
    UzenetLoadingPublish(
        12, 3, 32,
        16,                                         /* icon_y = row 2 */
        19 * 8,                                     /* hl_line = row 19 */
        (4u << 4) | 4u,                             /* hl_color: pal_fg[4] / pal_bg[4] */
        UZENET_BAR_FLAG_ANIM_TIP,
        120                                         /* ~2 sec skippable hold */
    );

    FS_Select_Cluster(sd, cluster);
    Bootld_Request(sd);
}
```

### Example C — Raw SPI RAM Publishing (Zero Flash Font Overhead)
If your game already has a font in flash or SPI RAM (like **UNOS** does in [`unos_publish_bl6_bar()`](../UNOS/main.c#L1558-L1593)) and you don't want to link `uzenet_bar.h`'s 665-byte font table, you can stream directly to Bank 1 (`0x1F400..0x1FF04`) using your own SPI RAM helper:
1. Zero `0x1F400..0x1FDFF` (`2,560 B`) in SPI RAM.
2. Convert your own font into row-interleaved `0x1F400 + r * 128 + g`.
3. Write bar glyphs `111..114` at `0x1F400 + r * 128 + 111..114`.
4. Write `pal_fg[16]` (`0x1FC50`), `pal_bg[16]` (`0x1FC60`), `ui_ctrl[16]` (`0x1FC70`), `linecol[192]` (`0x1FB90`), and `vram[912]` (`0x1F800`).
5. Write the 5-byte trigger `{ 'B', 'S', bar_row, bar_col, bar_cells }` at `0x1FF00` **last**.

---

## 7. Companion Bootloader 6 Features (Shells & Multi-ROM Games)

Games and shells (like UNOS or multi-ROM packs) can pair the `'B','S'` loading screen with Bootloader 6's ESP8266 AT commands (sent at `9600` baud before resetting/chain-loading):

| Command | Persistence | Behavior |
|---|---|---|
| `AT+UNRETURN="MYGAME.UZE"` | **RAM-only** (`0` flash writes) | One-shot return: after the launched ROM resets, BL6 reloads `MYGAME.UZE` instead of opening the menu. Hold any button/key at reset to open BL6 menu instead. |
| `AT+UNRETURN="MYGAME.UZE",1` | Saved to ESP NVS | Sticky Boot Shell: every normal boot loads `MYGAME.UZE` unless a button/key is held. Send `AT+UNRETURN=""` to clear. |
| `AT+UNBOOT="<target>"` | **RAM-only** (`0` flash writes) | Hands off a launch target to BL6 on reboot: accepts an SD filename (`"GAME.UZE"`), a `U:/` UNOSFS file (`"@U:/GAME.UZE"`), or an 8-byte online catalog `room_rom_id` (streams/updates from UzeNet automatically). |
| `AT+UNTHEME=<fg>,<bg>,<acc>` | ESP NVS (change-checked) | Syncs BL6's custom RGB332 menu & modal theme (`0..255` each) to match your shell/game. |
| `AT+UNPRESENCE=<0\|1>` | ESP NVS (change-checked) | Controls online presence visibility (`1` = `SHOW` default, `0` = `HIDE`). |

### ATmega644 Bootloader EEPROM Addresses
- **`EEPROM[0x0016]`**: `0` = enter BL6 menu on next boot; `1` = boot currently flashed app directly; `2` = return-to-ROM armed (used with `AT+UNRETURN`).
- **`EEPROM[0x0017]`**: BL6 option flags (`0xA0` magic high nibble + bits):
  - Bit `0` (`0x01`): Enable legacy BL5 `4.25 s` chainload safety delay on `Bootld_Request()` (default `0` = OFF).
  - Bit `1` (`0x02`): Skip SD CRC16 verification & run SD SPI at 14.3 MHz (default `0` = CRC ON).

---

## 8. Safety Checklist & Common Pitfalls

1. **Always probe for `>= 128 KiB` SPI RAM first.** A `64 KiB` SPI RAM wraps 16-bit addresses (or a missing chip floats `0xFF`/`0x00`). Only call `UzenetLoadingBegin()` after confirming 128 KiB SPI RAM (e.g. `SpiRamInit()` / probe returning `>= 2` banks).
2. **Silence SPI interrupts before publishing.** Call `cli()` (or disable video/audio rendering that touches SPI RAM) before calling `UzenetLoadingBegin()`, and keep SPI quiet until `Bootld_Request()` takes over.
3. **Never touch `0x1F400..0x1FFFF` after `UzenetLoadingPublish()`.** If your game uses SPI RAM for tile/audio buffers, keep them below `0x1F400` (`125 KiB`) when preparing a chainload.
4. **Watch the `icon_buf` horizontal margin.** On scanlines `[icon_y, icon_y + 15]`, VRAM columns `0..3` are replaced by the `16×16` icon + 8 px gap. Place text on those rows at `col >= 4` (or keep `bar_row` outside the icon's vertical span).
5. **Avoid `bar_row` overlap with `hl_line` unless intentional.** The 8-scanline highlight (`hl_line .. hl_line + 7`) overrides `linecol[]` on those 8 scanlines — which is actually a handy shortcut if you want a solid highlight box behind a single text row or behind the bar itself!
6. **Hardware vs. Emulator testing.** Test in `cuzebox-ex` (Bootloader 6 is the default bootloader; `-b 6` selects it explicitly) with a virtual SD card containing both your caller `.UZE` and target `.UZE`. Because `cuzebox-ex` emulates the real 128 KiB 23LC1024 SPI RAM and the real BL6 AVR binary at `0xF000`, your custom loading screen will render identically to physical hardware.
