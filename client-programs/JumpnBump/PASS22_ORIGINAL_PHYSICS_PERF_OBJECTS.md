# Pass 22 - raster sync fix, original physics parity, 60 Hz, spring + gibs, bot AI

## 0. Raster fixes (scrambled background / HSync off)

Reproduced in a headless CUzeBox build (`tools/headless_cuzebox`) with the
Pass-21 source exactly as built on 2026-10-05.  Four defects, all fixed:

1. **Every scanline was 1850 clocks, not 1820** (HSync lost).  In the 16-bit
   exact-row ROM chunk (`.Lx_a_rom_p4` aligned and `.Lf_rom_p4` fine-X) Pass 18
   put `dec r18` into p4, making that pixel slot 7 clocks: +1 per ROM chunk,
   +30 per all-ROM line (1845/1847 on lines with RAM tiles).  The `dec` moved
   back to p2's free slot; p4 is 6 clocks on both branch paths.
2. **Wrong SPI address on every line** (the scrambled background).  The Pass-21
   edge-cache window loaded tile0's pointer into r6:r7, but r6 still held the
   row-pointer address *low byte* that is sent right after that window, so each
   line streamed row pointers from `tile0_ptr_lo` instead of the run address.
   tile0 now goes through r2:r3.
3. **Black/garbage column at the right edge of every sprite cell.**  The
   RAM->RAM chunk overwrote X at p5, so p6 read pixel 7 from address `idx*64`
   and the next RAM tile started at its pixel 1.  The successor row is now
   built in Z and moved into X at p7.
4. **Edge pointers torn / stale.**  They were rebuilt during active video (left
   1-2 tiles wrong for a field whenever the camera moved).  They are now
   rebuilt at the start of the VBlank commit, and lines that the sprite pass
   patched with RAM-tile rows are restored the following frame.

Smaller timing items from the same audit: the first raster HSync was 5 clocks
late (gameplay entry `WAIT 1336 -> 1331`), the loading raster's first HSync 7
late (`1343 -> 1336`), both line loops exited 1 clock early (one NOP each),
and `RcProAmVmPublishFrame()`'s 13-clock CLI window could delay VBlank
equalising pulses by 8-16 clocks (CLI dropped in exact-row mode).

Result in emulation: **0 fields with any sync-edge deviation** over 6,000
fields in both test modes, and every sampled field (56 across fine X/Y 0..7)
matches bg.png pixel-for-pixel outside sprites.  `validate_mode18_pass22.py`
now statically checks that all 44 exact-row pixel slots are 6 clocks; it fails
on the Pass-21 source.

Reference: the released source (github.com/fabiangreffrath/jumpnbump), mainly
`steer_players()`, `collision_check()`, `player_action_left/right()`,
`processKillPacket()`, `update_objects()`, `cpu_move()` and `data/levelmap.txt`.
The original also simulates at 60 Hz, so its 16.16 constants map to Q10.6 by
dividing by 1024 with no time rescaling.

## 1. Performance: the game was running at ~56-66% speed

The main loop runs one physics step per Mode-18 commit.  Measured with the new
headless CUzeBox harness (`tools/headless_cuzebox`), the pre-Pass-22 build
(your gcc-5.4 `default/JumpnBump.hex`) completed only **10023 of 18000** fields
with idle input (55.7%) and ~66% with random input: whenever step + prepare did
not finish before VSync, `WaitFreshVsync()` skipped a whole field, so the game
itself slowed down (not just the frame rate).  Pass 22: **99.9%** (17990/18000),
0 black-field overruns, in both test modes.

| Phase cost (scanlines, avg / max) | before | after |
|---|---|---|
| edge pointers when the camera moves (was in prepare, now in commit) | ~25-33 | ~5-13, 0 if still |
| commit: `M18ProcessSprites` + HUD (4 rabbits) | ~96 avg | ~30 avg / 59 max |
| commit incl. edge pointers, spring animation and gibs | - | ~36-42 avg / 84 max (VBlank budget ~93) |

What changed:

* **Background restore from flash** (`M18_FLASH_BG_FETCH`).  Sprite cells used to
  re-read their background from the raw RGB332 SPI cache: per row a 32-bit
  address multiply, an SPI command/address and ~30 cycles per byte through
  `SpiRamSeqReadU8()`.  The game now supplies `m18_fetch_bg_rows()`, which
  decodes the tile's eight row pointers once and copies rows with an unrolled
  8x `lpm Z+ / st X+`.  The 93 KB raw SPI cache is no longer emitted at boot.
* **Direct row compositor** (`M18_FAST_ROW_COMPOSITE`).  One pass per source row
  for sprites <=16 px: the mask is shifted so the current pixel is always the
  same bit, the source pointer walks forward or backward (X flip), and the RAM
  tile is re-resolved only at 8-pixel cell boundaries.  No per-span calls or
  per-pixel source-X transforms.  `tests/m18_composite_equiv.c` proves it
  byte-identical to the old span path over 20,000 random scenes (sizes 1..16,
  flips, masks, palettes, clipping, overflow).
* **Edge pointers per tile row, and only when the camera moves.**  The 10-bit
  tile-id fetch no longer uses `uint32_t` (cell*10 is even, so a field never
  spans three bytes); eight 12-bit row ids are decoded from 12 contiguous bytes.
* **Material palettes read from flash** (`M18_SPRITE_PALETTE_PGM`): +1 cycle per
  opaque pixel, frees 64 bytes of SRAM (used by gibs/AI state).

## 2. Physics regressions fixed (original values in brackets)

| Area | Before | Now (original) |
|---|---|---|
| Variable jump height | none | releasing Up adds 32 [32768] while rising (`jump_abort`) |
| Jump buffering | edge-triggered | `jump_ready`: press in the air, hold, jumps on landing |
| Air momentum | braked 16 every frame | no friction in the air or on ice |
| Turnaround | 12 | 16 [16384] when accelerating against motion |
| Ice accel | 1 | 0.75/1 [768/1024], dithered; original edge-of-ice quirk kept |
| Ground friction | everywhere except ice | only on solid/spring underfoot |
| Rabbit/rabbit side bump | +-12 velocity nudge, bodies overlap / pass through | separated to exactly 12 px and x velocities swapped + reflected |
| Stomp rule | needed fall speed > 24 and 3 px overlap | `|dy| > 5 px` and upper rabbit `y_add >= 0` |
| Stomp rebound | fixed -176 | `-y_add`, at least -256 [-262144] |
| Head bonk | none | rising into a rising rabbit zeroes your rise |
| Collision box | 12x13 offset probes | 12x12 px on positions, as original |
| Map probes | inset x+3/x+12, y+2/y+13 | x, x+8, x+15 / y, y+15, y+16 as original |
| Spring | tile missing from the map | levelmap.txt row 14 col 9 restored; launch -391 [-400000], cannot be cut short |
| Water | 2 tiles deep, drag on x and y, jump anywhere | levelmap.txt is 1 tile deep; buoyancy 1.5, speed clamp 64, no x drag, jump only at the surface, settle on the surface |
| Animations | 3-state approximation | original 7-anim table (idle/run/jump/fall/sink/swim/dead) incl. frame ticks |
| Spawn | any blocking tile below | solid or ice below (never on the spring), as `position_player()` |

Respawn stays at 60 frames as requested (original: 5).  The corpse frame is shown
for the original 5 ticks, then hidden so its sprite budget goes to the gibs.

## 3. Objects

* **Spring board** - animated without a sprite.  The six original spring frames
  are composited over `bg.png` into 3x2 extra logical tiles (+51 rows, ~480 B
  flash).  On a bounce the game rewrites the spring's 16x3 row pointers in SPI
  VRAM (96 bytes, every third field for 18 fields); edge pointers and sprite
  restoration use the same overlay (`jnb_bg_tile()`).
* **Gibs** - up to 5 particles per burst (2 fur tufts in the victim's colour,
  3 flesh bits), original velocity range and fall/bounce/absorb rules, fur
  frame chosen from the velocity octant like the original `atan2`.  They are
  `M18Particle`s (5 bytes each) drawn from 12 flash templates; fur reuses the
  rabbit material palettes.  `jnb_select_gibs_m18()` only draws gibs that fit
  in the RAM tiles left by visible rabbits, so the 36-tile/4-rabbit worst case
  is never exceeded.
* Flies: intentionally skipped.  Not ported yet: skid smoke, water splash,
  butterflies, blood leftovers, flesh traces.

## 4. Bots

The released `cpu_move()` re-decides every frame.  Pass 22 keeps its rules
(chase nearest, run from a rabbit just above, calm when aligned, jump walls,
hold through two-tile steps, don't jump under a ceiling) but:

* commits to a pad state for a 4-11 frame reaction window (~70-180 ms) and leads
  the target only by velocity sampled at decision time, plus +-8 px aim error;
* roams when nobody is within ~160 px or when chasing stops closing distance;
* uses its own deterministic RNG, so bots never perturb spawns (link/UzeNet safe).

10-minute host tournament (`/work`-style harness, all four bots): idle time per
bot 95% -> 15-20%; P0 idle as a "human" is stomped ~3 times/minute.

## 5. Budgets (avr-gcc 7.3, Mode 18 default build)

| | before | after |
|---|---|---|
| flash (text+data) | 56,204 | 59,664 of 61,440 |
| SRAM bss+data | 3,789 | 3,811; emulator min SP leaves ~54 B headroom |
| link-cable build | 56,828 | 60,124 |
| UzeNet build | 57,972 | 61,278 (162 B left) |

Flash recovered for this pass: ban map packed to nibbles (-187 B), HUD digit
row-offset table replaced by 10 tile ids (-140 B), gib templates shared across
colours via a palette-select field (-384 B).

**Pre-existing risk, not introduced here:** link-cable and UzeNet builds add the
64+16-byte UART rings and end .bss around 0x1040, while the Mode-18 commit path
needs ~230 bytes of stack.  The pristine link build was already ~25 bytes short
under this measurement; consider `JNB_UART_RX_BUFFER_SIZE=32` for link builds.

## 6. Validation

`make validate` passes: host smoke (now 37 checks incl. levelmap, variable jump,
air momentum, turnaround, side bump separation, air pass-through, head bonk,
spring launch, roaming, reaction window, gib burst/expiry), link/UzeNet smokes,
Mode-18 smoke (spring VRAM writes/override), compositor equivalence, and the
asset/shape validators (updated for the new row count and palette path) plus
`validate_mode18_pass22.py` (spring frames decode exactly from bg.png +
objects.pcx).

## 7. Hardware checklist

1. `make clean && make` - linked-CALL timing check must still PASS.  The
   picture should be stable (no HSync loss) and the background unscrambled,
   including while the camera scrolls horizontally (fine X 1..7).
2. Four rabbits on screen: no black fields; game speed visibly faster than before.
3. Bounce on the spring (bottom middle, on the crate): plate animates, launch is
   higher than a jump; walking past it never shows stale pixels.
4. Stomp near other rabbits: 3-5 gibs, no flicker, no stuck/missing cells.
5. Tap vs hold Up: short hop vs full jump.  Two rabbits colliding mid-air bounce
   apart instead of overlapping.
