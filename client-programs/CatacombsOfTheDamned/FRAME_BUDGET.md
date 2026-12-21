# SRAM-front-buffer frame budget

This is the pre-optimization baseline. See [SPRITE_OPTIMIZATION.md](SPRITE_OPTIMIZATION.md)
for the implemented sprite optimization and repeated measurements.

Measured on the unchanged normal EX ROM, SHA-256
`0f8f4d56b2e9264c28fd84c43c6f644bdbcc214817e01863505ce91de20124e5`.
This is profiling work, not a renderer change. Default builds remain intact.

## Coverage and method

CUzeBox instruction counters and AVR instruction breakpoints measure emulated
CPU cycles; debugger/host waiting time is excluded. No instrumentation is added
to the ROM. Each capture checks that the sum of instruction cycles agrees with
the elapsed CPU counter.

Three generated first-floor maps use seeds `1234`, `beef`, and `c07d`. Each has
60 stationary, 60 turning, and 60 firing updates, followed by 32 camera probes:
four separated empty cells, eight headings each. Camera probes explicitly
teleport the player and restore health. They exercise real renderer/simulation
code on generated maps, but are fixtures rather than ordinary playthroughs.
Firing follows turning, so its viewing direction differs from the older
180-update pacing benchmark.

There are 636 measured updates: 540 input-driven updates and 96 camera probes.
This does not establish the absolute worst case: later floors, full enemy and
effect counts, bosses, and multiplayer still require dedicated stress coverage.

## Results

30 FPS allows approximately 954,545 CPU cycles, or 33.33 ms per update.

| Seed | Scenario | Average FPS | 95th-percentile frame | Slowest frame |
|---|---|---:|---:|---:|
| 1234 | Stationary | 24.55 | 45.28 ms | 45.37 ms |
| beef | Stationary | 25.55 | 44.47 ms | 44.49 ms |
| c07d | Stationary | 30.07 | 33.31 ms | 33.31 ms |
| 1234 | Turning | 29.11 | 43.49 ms | 45.50 ms |
| beef | Turning | 29.24 | 42.10 ms | 44.95 ms |
| c07d | Turning | 30.03 | 34.37 ms | 35.10 ms |
| All three | Firing after turn | 30.03 | 33.30–33.31 ms | 33.38 ms |
| 1234 | Camera sweep | 30.03 | 45.99 ms | 47.35 ms |
| beef | Camera sweep | 30.03 | 45.79 ms | 46.44 ms |
| c07d | Camera sweep | 29.57 | 47.14 ms | 48.47 ms |

An average near 30 does not mean stable presentation: long frames can alternate
with shorter ones. 162 of these 636 updates exceeded 34 ms, a threshold that
avoids counting tiny NTSC/pacing differences as major misses.

The slowest sampled update was seed `c07d`, camera probe 10, cell `(29,20)`,
heading 64, with eight active enemies. Its 1,387,920 cycles break down as follows.
These stage times **include interrupts**; they must not be interpreted as pure
game-code execution time.

| Stage | Elapsed cycles |
|---|---:|
| Input | 6,452 |
| Simulation | 10,760 |
| Rendering | 1,339,965 |
| Presentation | 30,606 |
| Pacing and foreground audio | 137 |

## Optimization priorities

Instruction attribution, which excludes callees and interrupt execution from
each function's own cost, identifies these targets in the slow stationary view
on seed `1234`:

| Work | Exclusive time per update |
|---|---:|
| Scaled sprites with outlines | 4.65 ms |
| Integer division helpers, across callers | 2.63 ms |
| SRAM front-buffer transpose/copy | 0.89 ms |
| Video scanout, HSync mixer/UART, and interrupt shell | 23.59 ms |

The last number is time consumed over a roughly 40.74 ms update, not a 23.59 ms
charge once per gameplay frame. Those interrupts continue at video rate. C-side
music processing outside the measured assembly region is additional.

The promising first target is `DrawScaledOutline` in `Draw.c`: its inner loop
performs scaling, transparency and outline decisions for individual output
pixels. A byte-mask/column implementation or a tightly controlled AVR inner
loop could preserve the appearance while reducing that cost. It needs exact
framebuffer comparisons, including clipping and occlusion, before replacement.

Wall drawing and division are the next targets. The SRAM copy is too small to
justify another buffer architecture experiment. Removing all of that copy's
cost would still not fix the observed slow views.

The observed 48.47 ms update needs about 15.13 ms less elapsed time to fit 30 FPS.
Because scanout/audio time is substantially fixed, achieving this requires a
larger percentage reduction in foreground work. A locked 30 FPS remains an
optimization goal, not an established capability.

### Isolated slowest-frame profile

Replaying camera probe 10 exactly reproduced all 1,387,920 elapsed cycles.
Its exclusive instruction accounting was:

| Work | Cycles | CPU time |
|---|---:|---:|
| Core scanout/audio/UART/interrupt region | 819,214 | 28.61 ms |
| All remaining foreground and C-side processing | 568,706 | 19.86 ms |
| `DrawScaledOutline` alone, included in the preceding row | 375,220 | 13.10 ms |

That sprite routine accounts for 66% of the non-core-ISR work in this view.
The continuously running video system leaves roughly 14 ms of foreground time
per 30 FPS update in these captures. This suggests saving roughly 6 ms of
foreground work in this view; halving the outlined-sprite routine would save
about 6.55 ms. This is a budget estimate, not a demonstrated optimization or a
guarantee about interrupt-phase alignment.

Other slow views have a different mix. Seed `1234` spends approximately 17.15 ms
outside the core ISR per stationary update, of which only 4.65 ms is the sprite
routine. Halving that alone would leave about 14.82 ms. Wall/vector drawing and
division therefore remain important even if the large-sprite case is fixed.

The most credible route is an exact-output sprite/outline optimization followed
by reduced division work in wall rendering, then a new deadline audit. No
visual compromises or gameplay changes have been made in this profiling pass.

## Reproduction

```sh
python3 Tools/profile_frame_budget.py default/frame-budget/seed-1234 0x1234
python3 Tools/profile_frame_budget.py default/frame-budget/seed-beef 0xbeef
python3 Tools/profile_frame_budget.py default/frame-budget/seed-c07d 0xc07d
python3 Tools/summarize_frame_budget.py default/frame-budget
python3 Tools/profile_frame_budget.py default/frame-budget/focus-c07d 0xc07d 10
```

Raw frame records, exclusive instruction profiles, screenshots, and the exact
ROM/ELF are retained in each seed directory. `default/frame-budget/summary.json`
contains the combined results. Measurements are emulator-based, not physical
console verification.
The isolated profile is in
`default/frame-budget/focus-c07d/camera-focus-10-instructions.json`.
