# Block Attack Uzebox C port starter

This is a stripped versus-only Uzebox C port skeleton. It keeps the gameplay core separate from rendering.

## Current target

The target is now a custom **30x26 8x8 tile mode** with gameplay blocks rendered as **2x2 metatiles**:

```text
field_start == 255 normal vram[] path for title/setup screens
static gameplay UI from vram[] in the 4-tile center strip
P1 visible field embedded in vram[] with independent vertical scroll
P2 visible field embedded in vram[] with independent vertical scroll
2 tiny 12x2 guard-row buffers for the scrolling-in bottom row
split-scroll cursor corners composited into ROM field tiles
```

## Screen layout

```text
x=0        background-only NTSC safe gutter
x=1..12    P1 field, 6 logical columns * 2 tiles
x=13..16   center gap/status, 4 tiles
x=17..28   P2 field, 6 logical columns * 2 tiles
x=29       background-only NTSC safe gutter

y=0..1     top status/title area
y=2..25    gameplay field area, 12 logical rows * 2 tiles
```

The fields start at scanline 16 and run for 192 scanlines.  Logical board row 0 is the partially scrolling-in row: it uses a darker render-only panel bank and is excluded from match detection until the completed rise promotes it to row 1.

## Tile contract

Core tiles:

```text
0  empty
1  frame / generic UI
4  normal garbage
5  grey garbage
6  hanging block marker
7  waiting block marker
8  cursor empty left
9  cursor empty right
10 cursor misc left
11 cursor misc right
```

Block/UI art:

```text
4..7      normal-garbage 2x2 quadrants
8..11     gray-garbage 2x2 quadrants
16..43    normal block quadrants: 7 colors * 4
44..71    matched/pre-pop block quadrants: 7 colors * 4
72..108   text/UI glyphs, stock-Mode-3 cursor sprites, garbage HUD icons
124..125  transient HANG/WAIT markers
128..155  split-scroll cursor corners over normal colored blocks
156..159  split-scroll cursor corners over empty cells
160..163  split-scroll cursor corners over normal garbage
164..167  split-scroll cursor corners over gray garbage
```

Quadrants:

```text
0 UL
1 UR
2 BL
3 BR
```

Core macros and cursor tile bases live in `ba_render.h`.

## Cursor rule

In the default split-scroll profile the field rebuild substitutes only the four
outer corner quadrants of the selected 32x16 pair with cursor-composited ROM
tiles.  Because those tiles live in the same source rows as the board, the cursor
moves vertically with that field's fine-scroll phase and does not require a
separate sprite/RAM-tile pass.  Empty, normal-garbage, and gray-garbage cells each
have matching composites.  `SPLIT_SCROLL=0` retains the stock Mode 3 four-corner
sprite cursor as a fallback.

## Field storage

`ba_video.h/.c` defines the custom-mode-facing data contract:

```c
u8 field_start;              /* 255 = normal vram[] screen, otherwise top scanline */
u8 field_end;                /* cached field_start + 192 */
u8 scroll[2];                /* independent fine scroll, 0..15 px */
u8 start_row[2];             /* prepared before visible scanout, tile-row offset */
u8 fine_y[2];                /* prepared before visible scanout, 0..7 */
u8 visible_rows_left[2];     /* visible vram[] rows left before switching to guard */
u8 *start_addr[2];           /* prepared vram[] field source row */
u8 *guard_start_addr[2];     /* prepared guard-row source */
u8 guard[2][12 * 2];         /* incoming bottom logical row only */
```

The gameplay logic is still 6x13 logical cells per player. `BA_VideoRebuildFields()` expands the 12 visible logical rows directly into the two field rectangles in `vram[]`, and expands the 13th scrolling-in logical row into `guard[]`.

## Packed gameplay cells

The full 6x30 gameplay/staging board is retained, but each cell is now a packed
16-bit `BA_Cell` instead of a 32-bit decimal-encoded value. Basic cells carry
color, motion state, a 0..63 event timer, and a 0..31 chain ID. Special cells
represent empty, popped, normal-garbage, and gray-garbage states with an 11-bit
garbage object ID.

Current host-side structure measurements:

```text
board per player   720 -> 360 bytes
BA_Game            988 -> 588 bytes
BA_Versus         1980 -> 1180 bytes
```

The host compiler has stricter alignment than AVR-GCC, so the target structure
size should be no larger; the real `.map` remains the authority after an AVR
build.

Memory cost for guard rows:

```text
12 * 2 * 2 = 48 bytes
```

This saves 576 bytes compared with full `fields[2][12*26]` buffers while keeping the active rasterizer simple: it still streams tile IDs; it only switches stride at the bottom from 30-byte vram rows to 12-byte guard rows.

Assembly-facing mirrors:

```c
u8 ba_vm_lines_until_field;
u8 ba_vm_field_lines_left;
u8 ba_vm_fine_y[2];
u8 ba_vm_p1_start_lo;
u8 ba_vm_p1_start_hi;
u8 ba_vm_p2_start_lo;
u8 ba_vm_p2_start_hi;
u8 ba_vm_p1_guard_lo;
u8 ba_vm_p1_guard_hi;
u8 ba_vm_p2_guard_lo;
u8 ba_vm_p2_guard_hi;
u8 ba_vm_p1_visible_rows_left;
u8 ba_vm_p2_visible_rows_left;
```

`field_start = 255` means title/setup/menu screens draw the normal single `vram[]` plane.

`field_start = 16` means gameplay scanout draws P1 field, then center `vram[]`, then P2 field.

## Particles

Each popped 16x16 block spawns four 8x8 particles. They update in pixel/fixed-point space but draw snapped to tile cells.

They reuse the same block quadrant tile bank:

```c
BA_BLOCK_TILE(color, quadrant)
```

So a popped block visually breaks into its actual UL/UR/BL/BR pieces. No separate particle tile bank and no sprites are required.
