# Finish and race analysis

Solo racing freezes the view on the player's final crossing. The game renders
that finish state once, then leaves its sprite tiles and camera unchanged during
the finish cue. Race logic remains frozen during the cue. When it ends, solo
play sets the visible line count to zero and runs the remaining cars through
the same physics and AI without sprite blits or frame waits.

The finish cue uses `audio/finish.mp3` (2.016 seconds), encoded for the shared
ADPCM SFX lane. When it
ends, the game turns black while the remaining cars are simulated. The
simulation has a five-minute simulated-time limit. Reaching that limit finalizes
any unfinished cars in
their current race order, behind the cars that actually finished. Each receives
a randomized extra 3Ã¢â‚¬â€œ7.25 seconds beyond the timeout and the preceding estimate.
Estimated total times carry a `+`, with a `+ EST` legend. Best laps remain actual
recorded laps; a car without one shows dashes.

Places 1Ã¢â‚¬â€œ4 earn 10 / 6 / 4 / 2 points, including estimated finishers. Points carry
across races until reset; awarding is idempotent and totals saturate at 65535.
Race analysis shows four fixed colored cards with car icons, position, total
time, best lap, points earned, and accumulated points. Times use `MM SS CC`.
A large checkerboard scrolls horizontally behind the cards. A or Start returns
to setup; B returns to the title.

The two-pads mode has been removed. Local setup offers Solo / Host / Join;
UART currently connects two consoles, and UzeNet supports up to four players.
Network games wait for all human cars to finish before this transition.

Race-car frames and palettes live in flash. Lossless 3bpp frames expand into
existing foreground scratch before the blitter reads them. LD plus NOP keeps
the former three-cycle LPM fetch timing. The 78848-byte SD bank at SPI 0x8000
contains reusable results/menu artwork and layout templates.
The results shader supports six solid colors and 32 reusable RAM tiles with
six CPU cycles per pixel. Timed assembly remains protected from linker
relaxation. An obsolete flash AI-route table was removed from the AVR link,
the countdown lamps use one 8x8 tile apiece, and the visible/offscreen driving
passes share one function to make room for flash sprites.

AVR GCC 5.4 release: 61,436 / 61,440 application bytes; static data 1751 bytes
plus 2048 aligned tile bytes and 16 palette bytes leaves 281 bytes for the stack.
Use `make -B` in `default`, then `make validate`. The suite executes the actual
results C state for laps, reverse crossings, timeout estimates, ranking, scoring,
carry, and saturation. It also executes the shader across 832 mixed tile rows
and checks SD asset checksums and the decoded finish cue.

For an unattended emulator race, build with
`make -B RCPROAM_LINK=0 RCP_TEST_FLAGS=-DRCP_TEST_PLAYER_AI` and run
`python3 ../tools/test_emulator_results.py --no-load` against a running CUzeBox API.
Rebuild with ordinary `make -B` afterwards to restore player control.


The supplied-audio emulator run verified lap 2 and final-lap messages, an
unchanged sprite tile buffer and race clock throughout the finish cue, zero
visible lines during AI completion, and all four results with correct points.
Menu music resumed on analysis and remained active after returning to setup.
The normal UART-enabled release passed all seven previews and the countdown
transition; driving added no late compositor frames or skipped sprites.

The seven-track catalog now normalizes updated source artwork and passes the
full track comparison and AI driving checks. See [track selection](TRACK_SELECT.md).

To replace the supplied jingle without re-encoding other audio, run
`make finish-audio` in `default`. This needs FFmpeg and Python. The generator
checks decoded headroom and writes `audio/finish_2bit_preview.wav` plus source
and encoded-audio hashes in `audio/finish_jingle.json`. `make audio` also uses
all three supplied MP3s, preserving the existing skid, collision, engine and
lap SFX. `audio/menu.mp3` loops on title/setup/preview/analysis screens;
`audio/count_down.mp3` plays once at the starting lights. Solo GO uses the
vertical-sync clock to stay aligned with the final countdown tone; network
GO follows the shared simulation clock. Music pauses for the countdown and resumes when its banner leaves. It also
plays on race analysis and the in-game menu. Decoded music and SFX peaks leave mixer headroom.
The audio bank is 371200 bytes on SD; MP3 samples occupy no application flash.
