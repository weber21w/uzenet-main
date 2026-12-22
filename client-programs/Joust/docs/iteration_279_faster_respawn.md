# Iteration 279: faster respawn tinting (local build 149)

Build 149 reduces respawn-related omissions by speeding up tinted sprite cells
and lowering their verified admission charge. It preserves the frame deadline,
62 RAM tiles, the 176-byte stack reserve, spawn-feet scenery priority and the
original Beginner no-hatching rule. Nothing was published; public build is 147.

The assembly cell renderer previously resolved a quadrant slot, multiplied the
tile number and rebuilt its destination address for every opaque pixel. It now
resolves the two destination row pointers once per row, using the same saved
registers. Missing slots use a zero pointer, since valid SRAM tile storage starts
at or above 0x100. The slot list remains foreground-owned and read-only for the
duration of the call. Destination pixels may alias between quadrants, and the
original y-then-x access order remains intact. No callbacks run during a cell.
The AVR T flag retains destination-nibble parity between address calculation
and blending; the interrupt handler saves/restores SREG. No extra register saves,
stack bytes or persistent state were introduced.

| Cell test | Build 148 maximum | Build 149 maximum |
| --- | ---: | ---: |
| Normal tint/underlay marker interval | 5620 cycles | 4859 cycles |
| Scenery-clipped marker interval | 5684 cycles | 4923 cycles |

The new test also reads Timer1 around the call, adding a small fixed overhead
inside the marker interval. Renderer worst measurements improve by about 14%.
All 61,440 pixel cases match retained C, including transparency, both directions,
all 64 alignments, five missing/aliased slot patterns, four source patterns,
mixed/opaque/black backdrops, four game tint values, clipping, guards and r1.

Uniform tint is charged 16 rather than 32 extra work units; underlay/clipped
feet use 24 rather than 40. Each test independently builds the existing base
row/mask cost and checks actual AVR call cycles against its per-blit allowance.
Minimum margins are 1968 cycles for normal mode and 3276 for clipped mode,
before the separate tile-copy and fixed frame allowances. The deadlines and
safety reserves are unchanged. Full runtime deadline tests remain necessary;
these fixture measurements alone are not an exhaustive whole-frame guarantee.
The C candidate-generator reference mirrors these constants; its prior version
is retained in `docs/reference/native_renderer_build148.c.txt`.

Instrumentation separates the preparation-time room guard from estimated
compositor-budget rejections. Both respawn scenes hit the latter; room-guard
stops and actual compositor overruns are zero. A budget rejection sets the stop
flag, so the count of rejection events can stay the same while more birds fit
before that rejection. Compare admitted bird appearances, not just rejection
events:

| Identical scene/rotation sequence | Build 148 | Build 149 |
| --- | ---: | ---: |
| Crowded respawn bird appearances, 397 views | 2082 | 2557 |
| Crowded respawn minimum/maximum birds per view | 4..8 | 5..8 |
| Broader spawn stress bird appearances, 147 views | 359 | 415 |

The focused scene draws about 23% more bird appearances, and the broader spawn
stress about 16% more. Heavy scenes still defer birds; flicker is reduced rather
than eliminated. Whole-scene compositor maxima can increase because more birds
are drawn. In the focused scene they rise from 82,877 to 85,991 cycles, still
within the deadline. Full-suite maxima remain 75,985 preparation and 98,061
composition cycles. These are suite observations, not exhaustive worst cases.

Validation uses AVR GCC 7.3.0 and the user's isolated OpenSSL CUEX build at
commit `70a80ad5dff491d4dab2b171fa5c2160883f5085`; remote HEAD matches.
Executable SHA-256:
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
All runtime probes explicitly use a 16-byte guard.

- 61,440 timed AVR pixel comparisons and 130,217 candidate/admission cases pass.
  Each timed pixel case checks its cost allowance; full command tails, work
  wraps, callbacks, rejection and guards match the C candidate model.
- 384 AVR gameplay updates match all 972 physical game bytes and carry against
  build 148. Portable packed/unpacked parity covers 19,200 frames.
- 11,120 fields cover 19 video scenes, with both audio backends independently
  exercising all 62 RAM tiles and both respawn regressions. Source pixels,
  sync, cadence, held images and compositor deadlines pass. The 148 feet fix
  remains: the pad hides 20 foot pixels and preserves two exposed pixels in
  the dedicated capture, with matching tint colors.
- Paired play, late join, both-seat menus/reentry, prediction, attract mode,
  sampled/fallback sound, all 19 synthesized effects, explicit no-SPI boots and
  an offline build pass. Hardware is untested. Current live TLS and authenticated
  scores were not retested; the existing score-adapter limitation remains.

Game RAM/fixed SRAM remain 972/1935 bytes. Stack available/required is 177/176;
measured peak is 145, leaving 32 untouched. Program grows 28 bytes to 61,350,
leaving 90 application flash bytes. Only the private tint assembly, admission
constants, noncompiled C reference and build ID change. No shared kernel,
firmware or production service changed; assembly conversion remains ongoing.

`tools/finalize_tint149.py` audits the complete build-148 manifest, old/current
source provenance, bounded production changes, unchanged gameplay, all three
unit dumps, per-cell timing margins, admission comparisons, complete runtime
reports, generated tile classification, ROM/HEX agreement, embedded payload,
stack guards and CUEX revision/hash. Source and evidence are archived under
`default/native/iteration279-build149/`; manifest/report:
`default/native/iteration279-verification.json`.

Latest local ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`822dce07279652c1070d346336afb53269a324f2d4ed727118b0eda52c3e49f4`.
Distribute only this padded UZE: packrom `dependency=` embeds all asset/data
payload. Its tail, asset offset 61952 and score-sector offset 185856 are
unchanged. Both online peers require build 149. Nothing was published.
