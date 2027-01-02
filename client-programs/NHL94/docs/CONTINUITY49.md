# Continuous gameplay corrections, candidate Build49

Production intentionally keeps 30 Hz live updates and 60 Hz stopped-play / penalty-shot updates. Do not reintroduce the predictive SNES CPU/cache workload into production. Its separate experiments remain useful reference work. Whole-match 1:1 parity and physical performance are not certified.

The candidate is not published to `uzenet.us/try`. Root `release.json`,
`validation.json`, `NHL94.UZE` and `source-manifest.json` still identify the
published Build48 snapshot. Build the current source for candidate49 or use its
separately packaged single padded UZE. Candidate firmware compatibility is
`220474701`; do not mix it with Build48's ESP profile.

A first private four-AVR integration run reached two matching checkpoints then
one peer stopped with UART error24 / 17 receive faults around packet342. A
traced retry passed four checkpoints with zero faults. Both outcomes are
retained in `tests/results/continuity49/four-transport-observation.json`.
The root cause and regression status are unresolved. This blocks live promotion;
a passing retry alone does not close the issue. Local AVR integration and the
series/broadcast presentation checks pass. Browser UART harness: 1,000 framed
model packets, baud guard and one-byte PA7 batch cap pass. The matching browser
WASM was compiled locally but has not been deployed or clicked through.

The local AVR soak completed 36,000 additional AVR video fields with changing controls and icon passes; 18000 input packets; 18024 pictures; no model/UART/video errors or stack-floor hits; measured STACK_PROBE margin 504 bytes. Explicit CU_NHL94_NATIVE_US=8000 assumption, not physical timing.

## Candidate resource use

| Item | Candidate49 measured build value |
| --- | --- |
| Single padded Style A cartridge | 469,688 bytes; SHA-256 in `candidates/build49.json` |
| Alternate Style B cartridge | 469,656 bytes; same native compatibility |
| AVR flash / static SRAM | 61,308 / 3,246 bytes; unchanged from Build48 |
| Xtensa profile text / data / BSS | 100,643 / 1,019 / 1,372 bytes |
| Isolated ESP application / existing slot | 896,512 / 917,504 bytes; 20,992 bytes free |
| Offline reference VM code / data | 152,506 / 9,664 bytes; VM is not deployed |

The firmware was relinked with the new native archive in a separate output
directory. SDK, TLS and network configuration were left unchanged. These
measurements establish build fit; ESP8266 execution time remains unmeasured.

## Reproduce the logic checks

From this NHL94 source directory, no original ROM is needed for the packaged numeric replay:

```sh
python3 tools/check_period2_full.py --build build/period2-full
python3 tools/check_period2_full.py --build build/period2-full-sanitize --sanitize
python3 tools/check_series_clinch.py --build build/series --sanitize
python3 tools/check_period3_start.py --build build/period3-start --sanitize
python3 tools/check_native_memory.py --build build/memory
python3 tools/check_native_soak.py --build build/soak
```

The complete second period restores gameplay state exactly once, then runs 14,233 returning original updates (238 fields, 63,180,287 compared bytes). It includes horizontal penalty-shot sequences. Its final non-returning `DoGameFrame` jumps to `PeriodOver` and is outside this fixture. Recorded interrupt/call/resource clocks and controller samples are supplied, including the original between-instruction input timing. The runtime scheduler is not under test here.

Fixture: `tests/fixtures/period2-full-timing.zlib`, SHA-256 `851916861b52353a6f739c5eaa61e33a9cda547452a5cd55a19b0aabf775decd`. Provenance and capture-source delta are adjacent. Reports are under `tests/results/continuity49/`.

Negative controls reject the old source without weakening comparisons:

```sh
mkdir -p build/negative
# At the uzenet-main repository root:
git show 89544aa:client-programs/NHL94/src/native/game.c > /tmp/nhl94-baseline48.c
# Back in client-programs/NHL94:
python3 tools/check_continuity_negative_controls.py --baseline /tmp/nhl94-baseline48.c --build build/negative
```

The baseline source SHA is `ade06942caf700543bf46195898660871f2d6efb279123cbb94d5b0baad78f5f`. The negative-control tool pins it. Unmodified Build48 misses the `FadeIn` call at phase frame 26020 (detected at the next boundary, frame 26354). A source with only `ScreenOn` corrected reaches phase frame 41339 and diverges in four seed bytes with fault `0x10fc1c`. The corrected source SHA is `1ff237be0e7a290dd3f6c841c4c02189b310258d9be18e20086e4a3170375c67`.

## Why those fixes are necessary

`ScreenOn` in original video logic calls `FadeIn` whenever brightness is not 15. Penalty progression calls `FadeIn` and then `ScreenOn`; both same-clock calls must occur. The first implementation had an empty `ScreenOn`. The harness still checks the duplicate boundary strictly.

A later collision pass first attaches the puck to an away skater, then checks a home skater's stick. Original PC `9e9a68` leaves team offset zero in `a0` after the pickup; the next contact uses it. The old C pass retained an animation pointer (`ecd9`), leading to read `fc1c` and skipping the next RNG roll. The corrected pass carries its local `a0` context through `puckglue`, `a2touchpuck` and `FallDown`, restoring the transient context pointer on all exits. No extra retained match state or RNG skip is added. The previous broad zero-read/ignored-write mask for display scratch (`2000..2b3f`) was removed. Both seed words now advance as observed (`1fc4:b2e1` to `3f88:7845`).

Build48's separate native series feature indexed `gspotwins[8]` although that compact array has eight entries. ASan/UBSan exposed the overwrite of adjacent `gsflags[0]`. Native series clinch selection now uses its existing two-side counters; ties cannot clinch. Ten controlled cases exercise either winning side, previous wins 0..3, celebration/pad release, next-game win preservation/reset, and tied regulation going to overtime. No full original playoff bracket is implemented.

## Re-capture / extend the original corpus

Original execution is reference-only. Use the user-provided normalized ROM (SHA in provenance), the existing instrumented Snes9x core and original transcription `ram.h` before native layout compaction. Apply `tests/fixtures/period2-full-capture.patch` to a copy of `tools/capture_stream_reference.cpp`. It adds observations and Start pulses while Intermission is active; it does not patch ROM bytes or CPU instructions. Build against the instrumented core as for the existing stream captures.

Run 48,000 fields, sample interval 1, with the historical `clock-input.csv` active input through field 14965, then neutral. Supply `NHL_IDLE_STATS_TRACE`, `NHL_PERIOD_RNG_TRACE` and the normal stream trace environment variables when those auxiliary logs are desired. Export the retained second period with:

```sh
python3 tools/export_period_timing.py --period 1 --capture /path/to/capture --reference-ram /path/to/original/ram.h --rom /path/to/user/nhl94.sfc --out build/period2-full
```

The exporter rejects missing NMI samples or incompatible state mappings. It consumes the observed Vcount endpoint, allowing a returning update to span more than one display field. Its original last-phase-frame-plus-one filter incorrectly dropped the final NMI of the third-period startup window; the raw sample was present. The corrected exporter still regenerates the complete Period 2 fixture byte for byte. The bundled `period3-start-timing.zlib` checks 1,181 returning updates (5,242,459 compared bytes), clock600 to517, and passes ASan/UBSan with no mismatches. This is partial Period 3 coverage: the 48,000-field capture ends during that period, not at its conclusion.

## Remaining work

1. Diagnose the intermittent four-player UART fault before live promotion; compare against Build48 under the same room seed and retain full transport timing in local logs.
2. Capture a complete third period and overtime with uninterrupted observation of period-counter resets; keep restored phase tests clearly distinct from continuous replays.
3. Decide how much original Intermission background-game simulation to retain. Natural observations show `UpdateScores()` consumed ten RNG calls after Period 1 in this reference and none after Period 2. This is state-dependent; do not add a fixed skip count. Menus and other games are omitted in production. The period replay starts after Intermission, so whole-match RNG continuity remains open.
4. Continue scenario coverage for multiple simultaneous contacts and goalie decisions using original traces. Do not tune scoring solely because one idle-human match is scoreless: original reference runs include both scoreless and scored outcomes.
5. Validate ESP8266 worst-call time, stack/heap and Wi-Fi behavior on real hardware when available. Software uses an explicit 8,000 us computation-delay assumption.

Always deploy one padded `NHL94.UZE` containing packrom's appended dependency. Style A remains default; Style B stays available through `--sprite-style B`. The matching compiled ESP profile is required; generic or older profile checksums cannot run a changed native model.
