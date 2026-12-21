# Boss, detached head, goblin and ending

The supplied `reference/amiga-remake/barbarian.c` is the behavior reference.
It remains unmodified. `tools/amiga_ending.py` restores boss and ending behavior
that was missing or different in the intermediate SDL translation, before
`tools/build_timelines.py` compacts the animation programs.

The detached head has six source frames, and the goblin has four walking
frames. Both are rendered independently of the fighters. The existing game
logic controls the head kick and body cleanup; rendering never edits game state.

The boss enters at the source's positions, walks the hero to the source's stop,
and casts the three original fireball images at the original projectile phases.
The head-hit comparison excludes its left edge; the leg-hit comparison includes
it. A hit retains Drax's casting image while the hero completes the death
sequence. Winning uses the original proximity condition, final positions and
princess pose, including its explicit horizontal mirror. The original black
cleanup mask is applied after drawing the actors.

Both messages are present: `Thanks big boy.` and `Your end has come!`.
Their 8x8 text uses the GPL Uzebox font copied into
`reference/uzebox-font-8x8.png`, adapted to the cropped display. This is a font
adaptation, not a claim that the original platform's font pixels are identical.
Opaque black/blue text is stored as 704 packed bitmap bytes in SPI RAM.
Per-buffer ending tags ensure that the loss message appears even when the
completed death pose is identical to the preceding image.

At the title/menu, Start selects solo play and Select selects two players.
START+SELECT retains the online join/leave shortcut. After either ending,
Start returns to the menu. All buttons must be released before another menu
choice, so holding Start cannot accidentally skip the menu.

To free application flash, the immutable animation programs now live after
the sprite poses in the resident SPI bank. Two 120-byte SRAM caches hold the
current programs, with length buckets limiting SPI reads. These caches and
the display histories are outside the unchanged 132-byte rollback state.
The two small-actor caches use 141 and 56 bytes; ownership swaps when needed.
The line transfer buffer is 80 bytes. The full bank is 25,169 bytes:
21,044 pose bytes, 3,421 timeline bytes including padding, and 704 text bytes.
All 73 previously shipped pose streams remain byte-identical; three fireball
poses add 118 bytes.

Build 8 SHA-256:
`c98b6c8279333b1a7d8bb86b1db30c04b612940f909f8e35b612267a0abe4efa`.
Application flash is 60,746/61,440 bytes, static SRAM 3,560/4,096, and SPI
reservations 116,738/131,072. The native AVR run left 199 stack bytes untouched.

Validation: 88,320 boss hitbox boundary cases, eight solo round transitions,
actual game ticks into victory and completed defeat, independent text bitmap
checks, and 83 AVR rendering/gameplay fixtures including both menu restarts.
Combat ran 500 game updates in 600 video fields (50 Hz), with no measured
deadline misses or audio underruns. The cadence sample had at most two idle
fields and three updates in a catch-up burst. Walking changed visible position
54 times in 120 video fields, with a maximum two-pixel step. At 66 simulation
frames shared with the unsmoothed capture, canonical movement cells matched.

Two actual AVR consoles also passed five distinct settled-state comparisons
in each of two sessions, 640 simulation updates including checksum-frame wrap,
with zero music underruns. One session used the unchanged emulator.
An instrumented private emulator traced successful backend ticket and peer-info
responses. Earlier attempts timed out waiting for that ticket before gameplay;
the intermittent connection failure is not resolved by these passing checks.

This does not establish a full natural eight-round playthrough or physical
hardware timing. Subsequent work adds blood, the dynamic HUD, mode/connection
menus and [foreground stage occlusion](foreground.md).

From `default/`, run `make check-ending` for the source behavior and text
checks, and `make check-spi-logic` for packed SPI program equivalence. Native
AVR ending, audio and cadence checks use `tests/check_startup.py --ending
--performance --audio --music-cues --cadence --emulator PATH` from the project
root. These use the saved linked ROM and do not modify the reference source.
