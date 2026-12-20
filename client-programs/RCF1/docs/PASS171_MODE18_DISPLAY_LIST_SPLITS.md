# Pass 171 - optional Mode 18 display list and arbitrary-line split screens

Pass 171 continues turning the SPI-VRAM renderer into a reusable Video Mode 18.
It adds an optional M74-style raster-event interface without making the active
raster parse a variable-length command stream.

## Build options

The feature is compiled out by default in the reusable mode headers:

```c
M18_DISPLAY_LIST=0
```

The R.C. Pro-Am diagnostic Makefile enables it so this pass can be exercised:

```make
M18_DISPLAY_LIST ?= 1
M18_MAX_SPLITS ?= 4
```

`M18_MAX_SPLITS` controls how many additional screen-section boundaries are
reserved. With the feature disabled, the Pass-170 raster path is compiled.
With it enabled, `M18_DIRECT_ROW_STREAM=1` is required.

The maximum internal raster-run count is:

```text
25 normal source-row runs + M18_MAX_SPLITS
```

Each extra split reserves one 15-byte hot descriptor and two stream bytes. The
run-start table reuses the old `row_start[]` storage; with four split slots it
only grows that existing array from 25 to 30 bytes. With the demo's four-split
setting the feature therefore costs about 77 bytes of additional persistent AVR
SRAM versus compiling `M18_DISPLAY_LIST=0` (including the stored user-list
pointer, run count/index and enlarged stream/hot tables). Games that do not
need raster splits should compile it out.

## User list

The initial command is deliberately small and extensible:

```c
#define M18_DL_CMD_SET_CAMERA 1u
#define M18_DL_END_SCANLINE   0xffu

typedef struct {
    uint8_t scanline;
    uint8_t command;
    uint16_t camera_x_px;
    uint16_t camera_y_px;
} M18DisplayListEntry;
```

Entries are sorted by screen scanline. `scanline=0xff` terminates the list.
`M18SetDisplayList(NULL)` means no user raster events; the normal camera supplied
to `M18PrepareCamera()` is used for the whole screen.

A camera command changes the world coordinate represented by the top-left of the
new section beginning at that scanline. The split does **not** need to be on an
8-pixel tile boundary.

Example two-way split:

```c
static M18DisplayListEntry split[2] = {
    { 96, M18_DL_CMD_SET_CAMERA, player2_x, player2_y },
    { M18_DL_END_SCANLINE, 0, 0, 0 }
};

M18PrepareCamera(player1_x, player1_y);
M18SetDisplayList(split);
M18ProcessSprites(sprites, sprite_count);
```

The top 96 scanlines use the camera passed to `M18PrepareCamera()`. Starting at
screen scanline 96, the second camera is used. Multiple camera entries create
three-way and larger splits up to `M18_MAX_SPLITS`.

Entries at scanline zero establish the first section and do not consume one of
the split slots. Multiple commands at one scanline are accepted so additional
command types can be added later without changing the list format.

## Why the active raster does not parse the user list directly

The M74-like behavior is retained but split into two stages.

During foreground frame preparation, `M18ProcessSprites()` consumes the optional
user list and compiles it into fixed-cost raster runs. A run ends at either:

- the next 8-pixel source-row boundary; or
- the exact scanline of the next display-list event.

For each run it precomputes the SPI map address, fine-X phase, starting source
pixel row, first two flash/RAM tile pointers, RAM override stream pointer and the
computed assembly dispatch target.

During active video the renderer therefore does only this once per scanline:

```text
read next run-start byte
compare it with current scanline
if it is not this line: keep current run
if it is this line: advance one run
```

The taken and not-taken paths are cycle balanced. There is no variable command
parser inside the HSync-critical raster. The new run selector is 47 cycles,
exactly 26 clocks more than the old 21-cycle camera/source-row calculation, so
it consumes the old 26-clock pre-render padding. First-pixel phase and the six-
clock pixel loop remain unchanged.

This also means the user's `M18DisplayListEntry` array is needed only while
`M18ProcessSprites()` prepares the frame. The active raster uses the compiled
run table instead of dereferencing the user list.

## Sprite behavior across splits

Sprites remain current-frame **screen-space** objects. The video mode still does
not restore old positions or adjust sprite coordinates when a camera scrolls.

If a sprite crosses a split, each portion is composited against the correct
background for that section. This is general-purpose behavior for cars,
projectiles, HUD-like scenery and other objects.

A split can increase RAM-tile demand if a sprite crosses it because the two
screen portions may require different background tiles. This is not hidden by
the mode. `M18_RAM_TILES` remains the game's explicit budget, and
`M18ProcessSprites()` reports overflow in the same way as before.

## SPI and flash behavior

The split path keeps the Pass-170 storage division:

- SPI RAM contains mutable map/VRAM tile IDs;
- 8x8 tile graphics remain in AVR flash;
- composited sprite/background tiles live in the Mode-18 RAM-tile pool.

For the ordinary NULL-list/single-camera case, the two leading map IDs per source
row are reused from `M18PrepareCamera()`'s cache. Enabling display-list support
therefore does not add 25 unnecessary SPI transactions every frame. Split
sections whose coarse camera differs perform a two-byte sequential map-ID read
for each new run.

## Diagnostic status

The default four-car stress test keeps `M18SetDisplayList(NULL)` so its 36-tile
load remains directly comparable with Pass 170. A host validation model exercises
an unaligned split at scanline 97 with a sprite crossing the boundary.

The Pass-162 aligned-scroll SPI fix, Pass-164 HSync cadence correction, Pass-165
RAM-chain zero-register fix and Pass-169 fresh-VSync recovery are retained.
