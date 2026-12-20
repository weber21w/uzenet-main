# Pass 238: lap feedback

Position ordering still updates immediately, but position-change badges are
suppressed for the first 600 simulated driving frames after GO (ten seconds).
Countdown and network stalls do not consume that time.

The existing route progress already counts laps. Feedback now uses the local
player's progress, treating the first start-line crossing as lap 1. A completed
lap plays the lap SFX and displays a one-row, two-second checkered top strip
with centered white text and a black outline:

* `LAP 2 OF 3` after the first completed lap.
* `FINAL LAP 3` after the second.
* `FINISH` after the third.

The HUD uses a fixed scroll phase for its eight scanlines. At the boundary,
the raster resumes the track's original pixel scroll phase; the camera is no
longer rounded to tiles. Camera centering moves down four pixels to account
for the reduced gameplay viewport. Full-screen scrolling returns when the strip expires.
A highest-lap marker prevents reversing across the line from replaying a notice.
Historical note: finish feedback now leads to the frozen finish and results flow
described in [race analysis](RACE_ANALYSIS.md). The default count is `RCP_RACE_LAPS` in
`rcp_race_feedback.h` (currently 3). Regenerate the GUI bank if changing it.

The local NES disassembly's `RaceProgress_UpdateAllCars_A9DD` queues SFX `$0A`
when the player's lap wraps. `Sfx_ProgressScoreTick_C8A3` contains ten pulse
events alternating timer periods `$55` and `$AA`, about 1301 and 654 Hz,
three NTSC frames per event. `tools/synthesize_lap_sfx.py` recreates that
half-second pattern with a pulse envelope and softened edges. It is synthesized
from the sound script rather than recorded from the NES APU.

The effect occupies SFX slot 5 in the existing 2-bit ADPCM lane alongside the
4-bit music stream. Its decoded preview is `audio/lap_2bit_preview.wav`.
The decoded peak is 42, within the existing SFX headroom limit of 52; earlier
music and effects are retained. The audio SD payload is 957,440 bytes. GUI
letters and digits use outlined checkered variants in the SD bank, keeping the
flash graphics tile count unchanged; the extended GUI bank is 6,656 bytes.

To regenerate the effect without re-encoding existing audio, run
`python tools/synthesize_lap_sfx.py`. To regenerate everything, use the existing
`make audio` target with its audio dependencies installed. Run
`python tools/build_banner_tiles.py` after changing lap-count text, then rebuild
the SD-ready UZE. Copy `default/RcProAm.uze` to the SD root as `RCPROAM.UZE`.

Ordinary C calls now use `-mrelax -mstrict-X`. Assembly builds use
`-Wa,-mno-link-relax`, and `tools/verify_asm_norelax.py` checks their ELF flags
before linking. The HUD switch replaces porch padding with balanced paths;
the longer loop branch is paid for by one less porch clock. HSync cadence
and audio timing remain unchanged.
The AVR 5.4 release uses 61,078 of 61,440 application bytes, leaving 362;
static SRAM leaves 348 bytes for stack.

`make validate` includes the actual feedback helper's host test, ten-second
suppression, lap/reverse/reset cases, banner layout checks, ADPCM pitch and
headroom checks, plus the existing physics, raster, audio and networking checks.
`validate_hud_scroll.py` executes the actual porch instructions across all 64
scroll phases and verifies constant cycles, pixel bases, edge pointers and wrap.
For a real emulator race, build with
`make -B RCP_TEST_FLAGS=-DRCP_TEST_PLAYER_AI`, run cuzeBox with its local API
enabled, then run `python tools/test_emulator_lap_feedback.py`. Rebuild with
`make -B` afterward to restore the normal title/menu release. The ordinary
release boot check is `python tools/test_emulator_boot.py`.
The emulator race check passed all three notices, their expiry, and the
ten-second badge suppression using the actual packaged UZE.
