> Retained-slot checkpoint. Current production adds idle music preparation
> and a 128-byte SPI PCM queue. See [music-ahead.md](music-ahead.md) for current
> budgets, ROM hashes, ownership rules and measurements.

# Retained display slot — 7 November 2026

The production display path now bypasses sprite preparation, blood updates and
composition when local canonical time has not advanced since the last render.
It keeps the completed front picture, increments the retained counter, services
the HUD and calls AudioRefill. There is no 60 Hz interpolation: fractional
position smoothing is driven by elapsed 50 Hz game ticks, and stays still on a
no-tick field. The video hardware continues scanning the retained picture.

`BarbarianDisplayFrame` owns this decision; `BarbarianRenderFrame` remains the
full renderer. The guard requires matching `g->frame`/`walkFrame`, valid display
state and an initialized HUD. Changed ticks, scene invalidation and pause/HUD
repair take the full path. Active online play always takes the full path because
rollback can change state without advancing the frame number. The simulation
clock and short-input retention are unchanged. No art or gameplay rules changed.

The prior path already retained identical composed images, but still prepared
sprites and updated blood first. In particular, active wound effects incremented
their dirty version on repeated display calls with the same game time. The new
path avoids that redundant composition as well as actor preparation.

## Current editions

| Edition | Flash / 61,440 | Free | SHA-256 |
| --- | ---: | ---: | --- |
| Original | 61,142 | 298 | 67ba7ca7af35ad13b87151670b836a01c4e4625db09d46be22f3c041b13b2103 |
| Public | 58,548 | 2,892 | f656fae4b350bcb684cb1deae893ad5da8d48c11b92d681c257f5c9df2522767 |

Each edition is one padded 325,671-byte BARBARIN.UZE with its concatenated
packrom dependency payload; no separate runtime files. Default stays original.
Payload hash is unchanged:
`aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e`.
Static SRAM remains 3,660 bytes, SPI reserved 130,864 (208 free). Original keeps
blood/decapitation, public uses KO. Laugh and neck-swing remain. Nothing published.
Physical hardware validation remains outstanding.

Rollback and evidence: `build/retained-slot-20261107/before/`, `slots/`, `native/`,
`stress/`. Prior HUD scheduling and delta-paint details are in
[hud-budget.md](hud-budget.md); music architecture is in
[resident-music-native.md](resident-music-native.md).

## Native measurements

Eight repeated-time display calls per mode with actual SPI/raster/audio. Both
builds' final visible viewports match their prior ROM exactly for idle, wound
and pending-health workloads. Canonical game bytes stay unchanged. Retained
calls have no full-render, BloodUpdate, pose-cache or graphics-read calls;
steady health has no graphics writes either. HUD changes still catch up.
Scene, initial-HUD, changed-tick and online exceptions force a full render.

| Edition / no-tick workload | Before mean ms | Now mean ms | Before max ms | Now max ms |
| --- | ---: | ---: | ---: | ---: |
| original / idle | 0.103 | 0.016 | 0.105 | 0.017 |
| original / wound | 6.343 | 0.016 | 15.552 | 0.017 |
| original / hud | 0.125 | 0.037 | 0.190 | 0.107 |
| public / idle | 0.088 | 0.017 | 0.089 | 0.023 |
| public / wound | 0.087 | 0.016 | 0.089 | 0.017 |
| public / hud | 0.108 | 0.038 | 0.174 | 0.107 |

These frozen-time fixtures measure redundant work, not overall gameplay frame
rate or an exhaustive upper bound on audio refill. The old endpoint includes
BloodUpdate, RenderFrame and the following refill; the new endpoint includes
the whole DisplayFrame wrapper. The baseline refill endpoint is verified.

Both final editions pass 1,200 combat video fields with 7,995 native music-frame
calls, exact first 128 synth parameter frames, unchanged resident score, zero
SD reads/seeks/LoadBG and zero music/SFX underruns. In this light combat run,
original has 1,194 display calls / 997 renders (197 retained bypasses); public
has 1,196 / 998 (198 bypasses). These counts are not a fixed scheduling guarantee.
Observed stack clearance is 140 original / 124 public. Pose/blood/decapitation
stress with changing HUD and both effects looping passes with zero underruns
and 119-byte observed clearance; the bottom 64-byte guard remains untouched.

Additional final checks: 114,920 ordinary + 76 overloaded/urgent HUD cases;
4,096 hit cases + 24 urgent fatal HUD cases; 21,046 immutable-state movement
renders; 155 linked SPI paths with 18-clock write spacing / 17-clock reads;
864 mixer paths with the existing 240-clock body / 258-clock wrapper. The
unchanged game clock passes 600 nominal display seconds and short-tap retention.

## Sixth-field music feasibility

Music is still serviced throughout rendering and waiting. This change makes a
no-simulation iteration cheap; it does not move all music work into that slot.
A 192-byte PCM4 FIFO holds about 25 ms, not the 100 ms between sixth-field slots.
At 15,180 samples/s, 100 ms is about 759 packed bytes before headroom, versus
191 usable current FIFO bytes. Expanding that FIFO directly would also require
changing its byte-sized indices and the fixed-cycle mixer. Only 436 static-SRAM
bytes remain for the entire stack; they cannot be consumed as a larger queue.

Heavy rendering already spans multiple video fields. Catch-up can contain both
ordinary and omitted simulation ticks, leaving no separate no-tick iteration.
A strict periodic music batch therefore needs an explicit maintenance deadline,
a queue sized for late service, and a policy for retaining a picture when a
maintenance deadline is due even after catch-up. Merely checking the clock's
sixth step does not guarantee an available 16.67 ms CPU window.

An isolated, non-deployable timing probe generates 40 native driver ticks
(about 100 ms of audio) per call with real scanout/mixer interrupts and score
SPI guards active. It holds the producer reentry guard and verifies exactly
40 driver calls with no nested refill. Output is discarded into existing scratch;
no staging writes or SFX refill work are included. Six cold initialization
samples are excluded below; each row has eight warm samples near song starts.

| Song | Sequencer/envelopes min–max ms | With PCM synthesis min–max ms |
| --- | ---: | ---: |
| 1 | 16.04–26.06 | 19.41–30.82 |
| 2 | 15.90–27.30 | 19.33–30.90 |
| 3 | 17.05–27.12 | 20.98–30.34 |

Observed batches already exceed the **16.67 ms** field budget: up to **27.30 ms**
without waveform synthesis and **30.90 ms** with it. Larger buffering alone
cannot make the unchanged generator fit exclusively into one sixth field.
These samples are sufficient counterexamples to that fit claim; they are not
exhaustive full-song worst-case bounds. The probe does not play or validate
its discarded audio as a new producer, and is not installed in production.
Production music remains unchanged and passes its independent native checks.
Probe source/build/measurements: `build/retained-slot-20261107/music-probe/`.
Reducing generator/SPI-wait costs or spreading smaller prepared batches is
necessary before adopting a staged producer.

One possible later storage experiment is to reuse part of the existing 2 KiB
rollback reservation while offline, then restore its network purpose on join.
It could stage generated PCM or roughly 40 sixteen-byte parameter records
(640 bytes per 100 ms), while retaining the small SRAM playback FIFO. Parameter
staging would leave waveform synthesis during rendering. This is a proposal,
not implemented; initialization, ownership, offline/online transitions, queue
sizing, timing and flash fit still need proof. Do not remove networking or its
rollback history without the user's instruction.

Reproduction from `/home/datastream/dev/uzebox-master/demos/Barbarian`:

```sh
env UZENET_DIR=/home/datastream/dev/uzenet-master/custom-firmware make -C default editions
python3 tests/check_retained_slot.py --baseline-editions build/retained-slot-20261107/before --output build/retained-slot-check
python3 tests/check_resident_music_native.py --output build/retained-audio-check
python3 tools/profile_render.py --rom-dir default/editions/original --output build/retained-render-stress --frames 8 --modes poses bloody decap --changing-hud --stack-canary --loop-sfx --pure-render --no-profile --emulator /home/datastream/dev/cuzebox-ex/cuzebox
```
