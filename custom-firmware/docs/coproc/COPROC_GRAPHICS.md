# UzeNet Coprocessor — 2D/3D Graphics, Tilemaps & 2.5D Portal Renderer

The Coprocessor includes a lazy-allocated internal framebuffer, a rich 34-opcode 2D/3D display-list rasterizer (`COPROC_CMD_FB_DRAW`), a hardware-accelerated **2.5D Doom/BSP portal engine** (`COPROC_CMD_PORTAL_RENDER`), planar tile/scanline compositors, and bandwidth-saving delta/RLE/BTC4 scanline streaming back to the ATmega644.

> [!NOTE]
> **Convergent, Reusable Primitives**: Every graphics opcode was chosen by comparing the shared drawing needs of 2D/3D Uzebox games, desktop GUIs (like UNOS), and retro video chips to distill a single flexible core. For example, `FB_TILE_BLIT` covers planar 2bpp/4bpp tile+OAM architectures generically, `RASTER_LAYERS` covers scanline bit-layer machines + hardware collision masks without hardcoding a specific console, and `PORTAL_RENDER` serves wireframe, solid, textured, and AVR span-based 2.5D engines through one unified scene format.

---

## 1. Framebuffer Configuration (`COPROC_CMD_FB_CONFIG = 0x20`)

```c
typedef struct {
    uint16_t width;
    uint16_t height;
    uint8_t  out_fmt;         /* COPROC_FMT_1BPP..8BPP or COPROC_FMT_HAM4 */
    uint8_t  clear_color;
    uint8_t  flags;           /* COPROC_FB_FLAG_* */
    uint8_t  reserved;
    uint8_t  ham_base[4];     /* HAM4 base RGB332 palette */
    uint8_t  ham_r_levels[4]; /* HAM4 red delta levels */
    uint8_t  ham_g_levels[4]; /* HAM4 green delta levels */
} coproc_cmd_fb_config_t;
```

### Pixel Formats (`out_fmt`) & Storage Flags (`flags`)

| Constant | Value | Description |
|---|---:|---|
| `COPROC_FMT_1BPP` | `0x01` | 1-bit monochrome (8 px/byte) |
| `COPROC_FMT_2BPP` | `0x02` | 2-bit 4-color (4 px/byte) |
| `COPROC_FMT_4BPP` | `0x03` | 4-bit 16-color (2 px/byte) |
| `COPROC_FMT_8BPP` | `0x04` | 8-bit Uzebox RGB332 |
| `COPROC_FMT_HAM4` | `0x05` | 4-bit Hold-And-Modify RGB332 streaming |

**Key `COPROC_FB_FLAG_*` bits:**
- `AUTO_CLEAR` (`bit 0`): Auto-clear FB after readback
- `ZBUFFER` (`bit 1`): Lazily allocate an 8-bit per-pixel Z-buffer for `TRI_Z`, `TRI_TEX`, `BILLBOARD_Z`, `SPHERE_Z`, and `PORTAL_RENDER`
- `DITHER` (`bit 2`): Ordered 4×4 Bayer dithering when down-converting to 1bpp/2bpp/4bpp
- `KEEP_PREV` (`bit 4`): Keep previous frame copy for `XOR_RLE` / `DIRTY_XOR` delta streaming
- `PACKED_2BPP` (`bit 5`): Store FB packed at 4 px/byte MSB-first (e.g., UNOS's `288×216` fits in `15,552 B`)
- `PACKED_4BPP` (`bit 6`): Store FB packed at 2 px/byte MSB-first (up to `256×192` in `24 KiB`, 16 colors)

---

## 2. Display-List Opcodes (`COPROC_CMD_FB_DRAW = 0x21`)

Pack any sequence of `COPROC_FB_OP_*` records into a single `FB_DRAW` payload (or invoke directly from the Coprocessor VM via `__fb_draw(ptr, len)`):

### 2D Primitives, UI & Text
| Opcode | Name | Purpose |
|---:|---|---|
| `0x01` | `CLEAR` | Fill entire framebuffer (and Z-buffer if enabled) |
| `0x02` | `RECT` | Filled solid rectangle (`x, y, w, h, color`) |
| `0x03` | `LINE` | Bresenham 2D line |
| `0x08` | `FLOOD_FILL` | Real scanline flood-fill (used by UNOS Paint) |
| `0x09` | `CIRCLE` | Filled or outline circle |
| `0x0B` | `BLEND_STATE` | Set alpha/additive/max/xor blend state |
| `0x0D` | `CLIP` | Set scissor rectangle `(x, y, w, h)` |
| `0x0E` | `BLIT_COPY` | Fast intra-FB rectangle copy (window scroll/drag) |
| `0x0F` | `GLYPH_RUN` | Batched 1bpp proportional/fixed font text rendering from arena slot |
| `0x13` | `PAL_REMAP` | Remap a rectangle through a 256-byte LUT slot |
| `0x15` | `GRAD_RECT` | Vertical RGB332 gradient rectangle (`c0 → c1`) |
| `0x1E` | `LINE_BATCH` | Batched clipped vector line segments (optional additive/max glow — Vectrex/arcade vectors) |
| `0x1F` | `STIPPLE_RECT` | Repeating `8×8` 1bpp stipple/dither pattern fill |
| `0x20` | `TEXT_GRID` | Arena-backed `cols × rows` text + attribute grid |
| `0x22` | `UI_BOX` | Composite 3D beveled GUI window/button/panel box |

### Sprites, Tilemaps & Retro VDPs
| Opcode | Name | Purpose |
|---:|---|---|
| `0x05` | `SPRITE` | Key-transparent sprite blit from `SPRITE_SHEET` slot |
| `0x06` | `TILEMAP` | Generic scrolling tilemap layer |
| `0x07` | `MODE7` | Affine perspective Mode 7 ground plane |
| `0x0C` | `ROTOZOOM` | Affine rotated/scaled/tiled texture blit |
| `0x10` | `TMS9918` | Full TMS9918A VDP renderer (ColecoVision / SG-1000 / MSX1) |
| `0x11` | `PARTICLE_BATCH` | Batched particles (inline or slot-backed, square or circle, optional Z-test) |
| `0x1B` | `STIC` | Native Intellivision AY-3-8900 STIC 16-color renderer |
| `0x1C` | `RASTER_LAYERS` | Generic 1bpp scanline bit-layer compositor + hardware collision overlap mask |
| `0x21` | `TILEMAP_4BPP` | Packed 4bpp multi-layer parallax `8×8` tilemap |
| `0x23` | `BITMAP_SCALE` | Nearest-neighbor scaled 1bpp / 2bpp-chunky / 2bpp-planar / 4bpp-packed VRAM blit (`DIRTY_MASK`, `TRANSP0`, fast row dup) |
| `0x24` | `TILE_BLIT` | Display-list wrapper for planar 1/2/4bpp tilemap + OAM sprites (callable directly from VM `__fb_draw`) |

### 3D Polygons, Columns & Textured Surfaces
| Opcode | Name | Purpose |
|---:|---|---|
| `0x04` | `TRI_FLAT` | Flat-shaded 2D/3D triangle |
| `0x0A` | `TRI_Z` | Z-buffered triangle |
| `0x12` | `BILLBOARD_Z` | Z-tested/Z-written scaled billboard sprite (with flip, column-clip, lighting) |
| `0x14` | `TRI_TEX` | Textured triangle (wrap/clamp, key-transparent, Z-test/Z-write) |
| `0x16` | `COL_CLIP` | Per-column `[top, bottom)` portal clip ranges |
| `0x17` | `TEX_COLUMNS` | Batched vertical textured wall columns |
| `0x18` | `TEX_SPANS` | Batched horizontal textured floor/ceiling spans |
| `0x19` | `LIGHT_TABLE` | Select `count × 256 B` light-level color remap table bank |
| `0x1A` | `POLY_FLAT` | Flat-shaded convex polygon |
| `0x1D` | `SPHERE_Z` | 3D lit/rolling/striped/spotted/specular sphere + soft `ALPHA50` contact shadow (used by 3D Billiards) |

---

## 3. 2.5D BSP / Portal Renderer (`COPROC_CMD_PORTAL_RENDER = 0x10`)

Renders an entire Doom/Duke-style 2.5D BSP portal scene from a `COPROC_BUF_PORTAL_SCENE` arena slot in one command (`coproc_cmd_portal_render_t`, 40 bytes):

- **Output modes (`out_mode`)**:
  - `0 OUT_WIRE_LINES` → replies `COPROC_RSP_LINE_LIST (0x90)` (clipped 2D lines, optional per-line color)
  - `1 OUT_FB_WIRE` → draws clipped wireframe directly into the coprocessor FB
  - `2 OUT_FB_SOLID` → solid/shaded walls + flats + skybox into FB
  - `3 OUT_FB_TEXTURED` → textured walls + optional perspective-correct textured floors/ceilings (`TEX_FLATS`) + skybox into FB
  - `4 OUT_WALL_SPANS` → replies `COPROC_RSP_SPAN_LIST (0x8C)` for direct AVR scanline engines (also available standalone via `COPROC_CMD_SPAN_WALLS = 0x0F`)
- **Scene options (`flags`)**: `FMT_COMPACT` (`9 B` nodes / `6 B` segs / `4 B` sectors), `CLEAR_FB`, `DITHER`, `OUTLINE`, `NS_SHADE`, `WRITE_Z` (writes wall depth to `fb_zbuf` so `BILLBOARD_Z` enemies clip cleanly behind walls!), `TEX_FLATS`.

---

## 4. Direct Tile/Bitmap Blitters & Framebuffer Readback

### Direct Blitters & Per-Scanline Effects
- **`COPROC_CMD_FB_TILE_BLIT (0x24)`** / **`COPROC_FB_OP_TILE_BLIT (0x24)`**: Planar 1/2/4bpp tilemap + OAM sprite blitter (Game Boy / NES / SMS / GG style tile engines).
- **`COPROC_CMD_FB_BLIT_BITMAP (0x25)`** / **`COPROC_FB_OP_BITMAP_SCALE (0x23)`**: Blits/scales 1/2/4bpp bitmaps with optional `COPROC_BMSCALE_FLAG_AA2X` 2×1 anti-aliased/subpixel downscaling (`256–320 px → 160 px` legible text).
- **`COPROC_FB_OP_SCANLINE_CTL (0x25)`**: Binds a per-scanline arena copperlist (`6 B/line`: `scroll_x`, `scroll_y`, `pal_shift`, `BLANK`) honored by both `TILE_BLIT` and `BITMAP_SCALE` (`slot = 0xFF` disables).

### Readback & Packing Modes
- **`COPROC_CMD_FB_READ_LINES (0x22)`**: Reads `[y_start, y_start + count)` rows → `COPROC_RSP_FB_LINES (0xA0)`.
- **`COPROC_CMD_FB_READ_RECT (0x26)`**: Reads a sub-rectangle `(x, y, w, h)` for dirty window updates.
- **`COPROC_CMD_FB_READ_STREAM (0x27)`**: Streams the entire frame in `chunk_rows` packets (`1..16` rows/packet) with zero per-chunk request latency.
- **`COPROC_CMD_FB_READ_DIRTY_BATCH (0x28)`**: Packs as many dirty strips (`RAW`/`RLE`/`DIRTY_RLE`) as fit inside `max_bytes` into a single `COPROC_RSP_FB_BATCH (0xA2)` reply with atomic `sent_mask[8]` and optional `COPROC_FB_BATCH_AUTO_DIRTY` (see [COPROC_EMULATOR_OPTIMIZATION.md](COPROC_EMULATOR_OPTIMIZATION.md)).
- **`COPROC_CMD_FB_SAMPLE (0x23)`**: Samples individual `(x, y)` pixel coordinates → `COPROC_RSP_FB_SAMPLES (0xA1)`.

| Pack Mode | Value | Best For |
|---|---:|---|
| `COPROC_FB_PACK_RAW` | `0x00` | Uncompressed raw scanlines |
| `COPROC_FB_PACK_RLE` | `0x01` | Run-length encoded scanlines (`0x80` = EOL) |
| `COPROC_FB_PACK_XOR_RLE` | `0x02` | XOR against `fb_prev` + RLE (requires `KEEP_PREV`) |
| `COPROC_FB_PACK_DIRTY_XOR` | `0x03` | Row-dirty bitmask + XOR_RLE changed rows |
| `COPROC_FB_PACK_BTC4` | `0x04` | `4×4` 2-color Block Truncation Coding (`4 B`/block, optional `DELTA`) |
| `COPROC_FB_PACK_DIRTY_RLE` | `0x05` | Row-dirty bitmask + RLE (**0 B shadow FB** — used by UNOS!) |
| `COPROC_FB_PACK_CCC` | `0x06` | `4×4` 2-color UzenetTube CCC row layout |
| `COPROC_FB_PACK_SPAN_RLE` | `0x07` | Row-dirty bitmask + per-row `[x0_byte, len, RLE]` |

Read flags: `EVEN`/`ODD` interlace, `DELTA` (BTC4/CCC changed blocks only), `HALF_X` (2× horizontal downsample), and `CAP256(n)` (caps reply payload to `n × 256 B` so bursts never overrun AVR VBlank buffers).
