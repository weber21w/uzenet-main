# Iteration 284: leaner coverage coordinate handoff (local build 154)

Build 154 removes repeated coordinate handling from JoustSpriteCoverage. The
partition leaf now masks the low three bits of r22 internally while preserving
its full original X coordinate, together with Y in r23. The wrapper can therefore
use r22 after the call and no longer needs to save X in callee-saved r17. It
never touches r17 and needs no register pushes/pops. Its x>=248 clipping test
becomes the equivalent (x>>3)==31 test; screen-edge and HUD rules are unchanged.

The dictionary's two-times-index address calculation also uses clr/lsl/rol/add/
adc instead of a multiply and its r1 cleanup. This retains full 16-bit offsets,
including indices with bit 7 set. The earlier multiply still clears r1 before
this sequence, and the partition leaf preserves zero-register state.

The complete wrapper saves eight cycles and one active stack byte per tested
call. The partition leaf alone costs one extra cycle for the internal mask;
that cost is included in the wrapper saving. Its input now accepts full byte
coordinates while retaining the same behavior for previously normalized dx.
Any-nonzero flip semantics and the existing 16-byte flash mask table are unchanged.
No new persistent RAM, lookup data, graphic variants or SPI dependency is added.

A new unit fixture runs identical old/current assembly with independent source-
row coverage C retained from tests/native_render_helpers_avr.c. One phase checks
all 131 production tiles at 64 alignments with five flip values. The other checks
every X/Y coordinate pair with a cycling production-tile and flip selection. Together
107456 cases check edge/HUD clipping, actual partition dictionaries and r1.
The old/current C oracle cycle totals are identical. Production C is unchanged.

| Actual AVR marker cycles | Build 153 | Build 154 |
| --- | ---: | ---: |
| Full coverage wrapper maximum |143 |135 |
| Coverage wrapper total, 107456 cases |15049984 |14190336 |
| Partition leaf maximum |48 |49 |
| Command generation maximum |1755 |1723 |

The coverage total saving is exactly 107456*8 cycles. The partition's 121600-case
fixture still matches the independent source-row and old row-scanning results,
including flip 0,1,2,128,255. Its aggregate grows 121600 cycles, exactly one per
call. The 130217-case append/admission fixture was rerun: commands, work totals,
wraps, callbacks, rejection and guards match the C model. Generated fixture
inputs remain byte-identical to build 153 except the intentionally changed real
coverage wrapper. Admission charges remain 12/20.

| Full-scene maximum, cycles | Build 153 | Build 154 |
| --- | ---: | ---: |
| Spawn preparation |34029 |33502 |
| Crowded respawn preparation |43977 |43754 |
| Battle/full-suite preparation |75295 |75063 |
| Spawn composition |73486 |73130 |
| Crowded respawn composition |84471 |84269 |
| Battle/full-suite composition |96602 |96373 |

These are measured scene observations including interrupt-phase effects. Both
respawn tests admit the same 493/2692 bird appearances, with zero room-guard stops
and physical compositor overruns. Heavy scenes still defer birds. Six exposed
foot pixels and 32 correctly occluded pixels remain in the dedicated capture;
all source/scenery comparisons pass. No physical hardware test was performed.

Validation uses the user's isolated OpenSSL CUEX at remote HEAD
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, executable SHA-256
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared executable was not rebuilt. Runtime probes explicitly request
`--stack-guard 16`.

- 107,456 full coverage cases, 121,600 partition cases and 130,217 append/admission
  cases pass with independent references and zero-register checks.
- Portable packed/unpacked parity covers 19,200 frames; AVR replay matches all
  972 physical game bytes and carry for 384 updates against build 153.
- 11,120 video fields cover 19 sampled-audio scenes and three synthesized-audio
  scenes. Source pixels, sync, cadence, held images, deadlines and use of all 62
  RAM tile slots pass for both audio backends.
- Paired play, late join, prediction, both-seat menus/reentry, attract mode,
  sampled/fallback sound, all 19 synthesized effects, explicit no-SPI boots and
  a 62-tile offline build pass. Current live TLS and authenticated scoring were
  not retested; the existing score-adapter limitation remains documented.

The wrapper shrinks 12 bytes and the partition leaf grows two, so program shrinks
ten bytes to 61326, leaving 114 flash bytes. Game/fixed SRAM remain 972/1935 bytes;
62 RAM tiles remain. Available/required stack is 177/176. Coverage uses one fewer
stack byte locally; whole-suite peak 145 and 32 untouched remain unchanged. The
176-byte reserve is preserved. Normal/tint kernel assembly, graphics, gameplay
and the original Beginner no-hatching rule are unchanged. No shared kernel,
firmware or production service changes. Full C elimination remains ongoing;
this step optimizes existing assembly and introduces no compiled production C.

`tools/finalize_coverage154.py` checks the previous immutable manifest, old/current
source provenance, exact bounded wrapper/leaf changes, unchanged C/kernel/data,
symbol/program savings, preserved reference C, generated fixture inputs, old/new
unit SRAM dumps and timing, runtime guards, CUEX revision/hash, feet classification,
ROM/HEX identity and unchanged embedded payload. Source/evidence archive:
`default/native/iteration284-build154/`; manifest/report:
`default/native/iteration284-verification.json`.

Latest local ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`d460f537408887058c2752b5f64f1160498a01be61973af2c951dbba940d2a6b`.
Only this padded UZE is distributed: packrom `dependency=` embeds all assets/
data. Asset offset 61952 and score-sector offset 185856 are unchanged. Both peers
need build 154. Nothing published; public build remains 147.
