# Monster setup and sprite restoration in assembly

LevelMonster and PlayerSpritesRestore now run in `foreground.S`. Their C
implementations remain in `tests/reference/monster_draw.c` for equivalence
checks. Normal and TAS builds share the assembly, with no new gameplay
exception or compatibility flag.

LevelMonster still calls MonsterArt before reading the animation phase,
ORs the full palette and phase bytes, then stamps all four tiles. Its
temporary frame combines four reference bytes and four palette bytes:
MonsterArt's fifth output byte becomes the first palette byte after phase
annotation. Four stores replace the palette memset call. Four saved
registers and eight local bytes replace five saved registers and nine
local bytes, saving **two stack bytes per invocation**. MonsterArt and
Stamp remain unchanged, including their special portal, slime, sorcerer,
generator and dragon art handling.

PlayerSpritesRestore preserves its existing optimal instruction sequence:
zero count makes no call; a nonzero count restores the packed cells before
clearing the global count. Its conversion contributes to the assembly
implementation without claiming an independent speed or size improvement.
RestoreSpriteCells, compositor logic, actor scheduling, raster code, SPI
protocol and interrupt settings are unchanged.

## Build and regression results

Normal BL5 flash falls from 60,884 to **60,872 / 61,440 bytes**, recovering
12 linked bytes and leaving **568 free**. LevelMonster itself shrinks from
82 to 76 bytes; linked call layout accounts for the remaining savings.
PlayerSpritesRestore remains 22 bytes. Static SRAM remains **3,881 bytes**,
with the same 215-byte stack reserve. The single-file UZE remains
38,704,128 bytes with all 114 bundled assets verified. SHA-256:
`f128000da4bfcdfaeaaf1f50f6d92b88925c266c82d7a26b9747a2bbc1efd99a`.

`tools/check_monster_draw.py` passes **196,864 AVR comparisons** with retained
C: every kind/direction byte pair, every coordinate byte pair, every palette
and phase pair, and all 256 sprite-count values. Art and stamp traces match.
A mocked art helper also changes the phase, verifying it is read after art
selection. Sprite restoration verifies zero-count skipping and that the
count is cleared after the helper returns, even if that helper changed it.

`tools/check_monster_draw_emulator.py` passes **208 production comparisons**
using real MonsterArt, Stamp, tile expansion and SPI writes. Coverage includes
23 kind/family values, directions 0/1/3/7 and 255, both CHR phases, seams and
bottom edges, with actual sorcerer tiles loaded for that family. Visible and
backing maps, palettes, decoded bytes, panorama pixels, descriptors, tile
counts and return ABI match. All **192 ISR-free calls save 40 cycles**;
sixteen additional calls retain normal interrupts. Interrupt masking is
confined to the timing fixture. Its minimum untouched stack guard improves
from **154 to 156 bytes**, which is not a whole-game stack bound. The tested
fixture matches the production UZE after undoing its drawing-entry jump
and firmware CRC.

The complete sprite-composition comparison passes all **16 cases**: both
player counts, eight fine offsets, hero poses, arrows, alternating demon
shots, HUD pixels and packed cell descriptors. Its minimum untouched stack
guard remains 137 bytes; this is not a whole-game stack bound.

A 300-update level-ten two-player walking/shooting run retains zero missed
frames. Every health, monster-movement and actor-work sample matches the
previous build. Measured average update time falls by about 7.94 cycles to
85,407.27; maximum is 110,801. These measurements include interrupt time.
The trace is in `build/monster-animation/monster-draw-fire/`.

The original firmware and sources are in `build/monster-draw/before/`.
Reports are in `build/monster-draw/`. Every emulator run reuses
`default/cuzebox.exe`. No full TAS replay or hardware timing certification
was performed for this equivalent conversion. The uzenet.us publication
is unchanged.
