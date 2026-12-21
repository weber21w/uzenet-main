# Dragged bodies, small trails and opponent palettes

Both ordinary knockout corpses (states 78/79) and headless corpses (80/81)
use the walking position filter once the gnome actually starts pulling them.
The first pull clears the fighter's former walking-mode history, so an earlier
backward walk cannot cause a one-cell snap. Until the first pull, the body stays
at its canonical position. Collision cells, the gnome's rules, animations and
round progression are unchanged. Rewinds and scene changes retain the existing
visual-history reset behavior.

Small, deterministic two-mark patterns leave a sparse trail as the rendered
body advances. Their positions and rows vary without consuming gameplay random
numbers. Drops are stamped into the clean floor background. A completed spray
or a knockout needs only the eight floor rows repaired when a trail mark is
added, rather than a full spray-region redraw. The gnome and flying head keep
their existing sprite slots. A rewound drag restores the floor checkpoint and
replays only the marks up to the corrected position. Knockouts never emit the
large decapitation spray or pool, including during trail reconstruction.

The original gnome reuses `reftemps` and, during head kicking, `reftempsB`.
Blood now retains a cosmetic death epoch on the canonical game-frame clock.
Reusing those source timers therefore cannot restart a spray, move its origin
or erase its pool while the gnome approaches and drags the body.

The source loads `AMIGA/spritesB/spritesB0..7` according to IA. The eight
original standing images are preserved under `reference/amiga-assets/spritesB`;
`tools/build_enemy_colors.py` derives their skin and clothing DAC values.
`data/enemy-palettes.json` records source hashes and original RGB colors.
Opponent skin uses palette slot 6 and clothing uses slot 9. Background packing
excludes both slots, so changing opponents cannot recolor scenery. Blood keeps
its red slot 3. The forest uses the otherwise unused Drax-tan slot for its tree
browns; the boss arena restores Drax's tan. Heads and corpses keep their opponent's palette; Drax and the
princess keep their own original colors. Versus mode uses IA 0 as initialized
by the existing frontend/network code.

To fit the application, background palettes and constant initialization stores
now reside in the immutable SPI bank. Round setup still computes the eight body
coordinates from the *old* fighter positions before applying constant stores.
Retained fields are untouched. The startup template comes from the unchanged
source defaults. Tests compare all state bytes for 256 startup patterns and
65,536 round-reset coordinate combinations. These are setup-time reads, not
extra per-frame gameplay processing.

The eight regular blood animations still have 32 frames each. An additional
tiny trail pattern per variant makes a 33-entry index stride, stored in 6,150
SPI bytes. The bank also includes 112 background-palette bytes, 164 round-store
bytes and a 132-byte startup template. The complete resident bank is 32,258
bytes. SPI reservations are 124,467/131,072 bytes, leaving 6,605 bytes in gaps.
The current application uses 61,416/61,440 flash bytes and 3,580/4,096 static
SRAM bytes. `-fno-tree-ter` keeps AVR register-pressure overhead within budget;
the raster and mixer assembly remain unchanged.

Host checks cover the original eight palettes, every packed background byte
excluding enemy-only slots, smoothed drag entry after a different walking mode,
screen boundaries, shared timer reuse, sparse trails and both kinds of trail
rewind. `make check-blood`, `make check-enemy-colors` and `make check-spi-logic`
run the relevant checks. The linked fixtures use
`tests/check_startup.py --ending --drag --audio --performance --music-cues
--emulator PATH`. Outputs are under `build/drag-final`.

The linked suite covers 94 fixtures, including both drag types, all eight
palettes and trail rewinds. A 96-tick headless-body sample changes position 42
times, with a maximum one-pixel step. Ordinary knockout dragging also has a
one-pixel maximum step and no decapitation spray. The trail adds only a handful
of red floor pixels over the samples. The packed logic oracle continues to
match 2,642,784 complete passes and ordered sound events.

The final AVR run records 50 Hz gameplay, zero raster misses and zero music or
effect underruns, with 168 stack bytes untouched. The measured trails add eight
red pixels while dragging the headless body and four for the ordinary knockout.
The painter also handles corrections between the two death kinds, clearing a
predicted decapitation's gore when the result is corrected to a knockout.
Current ROM SHA-256:
`cabeaa2253c97734f48dfe16bdf40db781be622dbebeb617b0366246902b812c`.

These changes form development build 9. Release evidence and the source archive
are staged under `build/publication-20261027-build9`; the public catalog and
download hashes are checked by `tools/verify_publication.py` after publication.
