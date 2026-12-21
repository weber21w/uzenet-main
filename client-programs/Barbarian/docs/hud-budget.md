> HUD checkpoint. Current production adds an explicit retained no-tick path;
> see [retained-audio-slot.md](retained-audio-slot.md) for current ROM hashes,
> budgets and measurements. HUD deferral/delta painting below remain in use.

# HUD scheduling and changed-segment painting — 7 November 2026

Production now paints health after fighter composition/presentation. If a video
field is already pending (`GetVsyncCounter()!=0`), an eligible changed gauge can
wait for a lighter render. This includes time spent in the tick's logic, audio
and rendering since the main loop cleared the counter. It is a pending-field
heuristic, not a precise measurement of milliseconds spent inside Compose.

A deferred slot does not update `barbHudShown`, touch SPI or call AudioRefill.
It rewinds the HUD phase so the same eligible gauge retries next render, using
the latest game health rather than storing an obsolete target. After two such
deferrals the next eligible call must paint even if it is still busy. A light
retry paints immediately. A stable pair of requested gauges catches up within
eight calls under continuous heavy load, including the normal staggered rest
slots. Initialization and a changed gauge reaching zero bypass deferral. The
fatal-hit callback still selects the victim's immediate next HUD slot.

Gauge updates now paint only the segment between the old and new endpoints,
using steel for lost health and red for recovered health. Both fixed buffers
receive the same three rows. One health point changes two packed bytes per row
per buffer: **12 bytes total instead of 144**. A complete 12-point change still
writes 144 bytes; initial HUD construction remains 480. Every gauge commit has
six guarded SPI writes and one refill, retaining the existing bus/raster guard.
No game health, simulation clock, input, fighter pixels, source assets or music
sequencer was changed.

## Builds

Both editions are single 325,671-byte padded BARBARIN.UZE files with their
concatenated packrom `dependency=` payload; no separate runtime DAT files.
Default remains original. Nothing uploaded/published.

| Edition | Flash / 61,440 | Free | SHA-256 |
| --- | ---: | ---: | --- |
| Original | 61,062 | 378 | d9aa18e6ef84f58118f0327540bbdd90bf9ec1e76d94ba37c41a6082bfff451e |
| Public | 58,442 | 2,998 | c652c909bec1b8516150240f472929b7474463c699b275722a72654c2e5c9f2b |

Static SRAM is 3,660 bytes (436 left for stack); SPI remains 130,864 reserved,
208 free. The appended payload hash remains
`aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e`.
All three music scores remain resident; scene-background SD loads remain.
The prior native-music implementation/evidence is documented in
[resident-music-native.md](resident-music-native.md).

## Verification and performance

Evidence and rollback copies: `build/hud-budget-20261107/` (`before/` contains
both prior ROMs and the changed source). Intermediate `profile-after/` and
`native-music/` reports describe the first deferral-only build; the final
changed-segment build uses `final-24/` and `native-final/`.

The independent linked AVR HUD check covers 114,920 ordinary combinations and
76 busy/urgent/retry scenarios, exact pixels in both buffers, no writes on
skipped slots, latest-value retries and bounded overload. Fatal checks cover
4,096 hit cases and 24 urgent HUD cases with the heavy flag set. The host
movement check passes 21,046 immutable-game-state renders. SPI/mixer checks
retain the existing cadence and interrupt behavior.

Both final editions pass 1,200 emulated combat fields each: zero SD reads/seeks,
zero music/SFX underruns, 128 returned native synth parameter frames exact,
and resident score unchanged. Observed stack clearance is 125 bytes for
original and 128 for public. Public additionally exercises changing gauges in
moving/pose workloads with exact shared-buffer pixels. An additional changing-HUD
pose/blood/decapitation stress with both real effects looping passes with zero
underruns and 123-byte observed stack clearance (64-byte guard untouched).
These observed canaries are not an exhaustive stack bound.

The matched profiler's `--changing-hud` option varies both health levels on
every evaluation and resets the pending-field counter at entry in both ROMs,
then lets real emulated interrupts advance it. This isolates render load from
unrelated debugger time. Both HUD buffers are checked against the independently
rasterized *shown* health after every render, including deferred frames. The six
workloads have 24 measured evaluations plus two warm-ups each. Times include
interrupts, raster exclusion and native audio work inside the render, excluding
the caller's later scheduler wait.

| Workload | Before mean composed | Now mean composed | Before maximum | Now maximum |
| --- | ---: | ---: | ---: | ---: |
| moving | 22.28 | 22.07 | 31.64 | 31.49 |
| wound | 18.83 | 18.40 | 33.08 | 32.93 |
| camera | 22.77 | 20.42 | 33.25 | 33.18 |
| poses | 27.12 | 27.50 | 34.65 | 33.79 |
| bloody | 20.89 | 21.00 | 28.78 | 30.91 |
| decap | 17.60 | 18.74 | 26.78 | 30.40 |

The highest observed composed render falls from **34.65 to 33.79 ms**. Camera
mean improves by 2.36 ms. Pose/blood/decapitation means regress; blood and
decapitation peaks also regress. Do not describe this as a universal speedup.
These HUD-stress snapshots vary both health values even during death poses.
All 144 measured fighter submissions match the baseline; all 156 evaluations
including warm-up pass exact shared-HUD-buffer checks. Music and both effect
underrun counters remain zero throughout.

These are sampled emulator workloads, not an exhaustive worst-case guarantee.
The bounded retry deliberately allows some HUD work during sustained overload;
changing its placement can shift raster/audio timing and individual peaks.
Physical display-hardware validation remains outstanding.

Reproduce from `/home/datastream/dev/uzebox-master/demos/Barbarian`:

```sh
env UZENET_DIR=/home/datastream/dev/uzenet-master/custom-firmware make -C default editions
python3 tests/check_hud_asm.py
python3 tests/check_decap_health_asm.py
python3 tests/check_walk_motion.py
python3 tests/check_resident_music_native.py --output build/hud-native-check
python3 tools/profile_render.py --rom-dir default/editions/original --output build/hud-profile --frames 24 --modes moving wound camera poses bloody decap --changing-hud --pure-render --no-profile --emulator /home/datastream/dev/cuzebox-ex/cuzebox
```

Deploy only the selected `default/editions/{original,public}/BARBARIN.UZE`, keeping
that filename. Original includes blood/decapitation; public uses KO without them.
