# Wall-line batching and broader frame-budget tests

See [SPRITE_RUN_OPTIMIZATION.md](SPRITE_RUN_OPTIMIZATION.md) for the subsequent
sprite optimization and repeated stress results.

The default Standard and EX ROMs now batch each vertical run of a vector wall
line into one masked span. The original Bresenham stepping and endpoint rules
are preserved. Single-pixel runs retain the pixel path. Pixel-address helpers
also replace `(y >> 3) << 7` with the equivalent `(y & 0xf8) << 4`.

This is a small optimization: in seed 1234's stationary scene, the combined
exclusive cost of wall-line, vertical-span and pixel/address helpers drops from
2.148 to 2.050 ms per frame. Those helpers also serve other drawing operations,
so this is not a pure wall-only measurement. Flash usage falls by 66 bytes in
each variant, with no additional static SRAM.

## Correctness and builds

- `Tools/test_wall_line_c.py`: 50,000 actual-C comparisons against the frozen
  pre-change routine, covering slopes, both colours, clipping, horizon tilt,
  random existing framebuffers and surrounding memory guards. All pass.
- `Tools/summarize_wall_line_stress.py`: all **1,188 complete AVR framebuffer
  hashes match** their before captures; map hashes, camera fixtures and active
  enemy counts match as well.
- Both ROMs build successfully with bundled music and SRAM front buffers.
- Instruction-level stack checks leave 123–154 bytes above static data in these
  benchmark scenarios. The two-emulator test leaves 125 bytes on each instance.
- `Tools/test_uzenet_avr.py` passes: 181 synchronized gameplay states, recovery
  from the injected lost reply, and zero reported UART overruns. This uses two
  AVR ROMs and the modeled peer transport, **not the deployed Internet server**.

| Variant | Flash bytes | Static SRAM bytes | SHA-256 |
|---|---:|---:|---|
| Standard | 61,132 | 3,698 | `1db90cc2f69c61d8acc127822f07ae714b36c5a152a048ac5e9ece2c86b5b456` |
| EX | 60,978 | 3,728 | `ecda8bc001a5c2908885c3ef1dd2b1a27b111c0b4745515ef8f7229befe2d706` |

## Broader coverage

The original three first-floor maps still pass: 636 measured updates, no frames
over 34 ms, worst frame 33.381 ms. Work through Display finishes at least 0.93 ms
before the nominal 33.333 ms budget in this suite. This metric includes
interrupts and excludes the subsequent foreground audio refill/pacing stage;
it is not a guarantee of 0.93 ms of free CPU time.

Two additional generated maps use floor 5 / seed beef and floor 10 / seed c07d.
The debugger sets the floor before normal level generation, so the latter uses
normal boss-floor setup. Each gets the original 212-frame protocol plus two
32-view crowded sweeps, for 276 updates per floor.

Crowded fixtures reset all 19 enemy slots, all four projectile slots and all
four six-particle systems before each tick. Actors are packed into nearby empty
cells with subcell offsets; some overlap deliberately. Health is restored, and
floor 10 includes a boss-flagged enemy. Walls and visibility data are unchanged.
The renderer retains its normal eight-drawable queue limit.

The second crowded sweep also enables the remote-player **rendering path**
temporarily, with a live nearby player sprite. Simulation and transport remain
single-player for those fixtures; this does not measure a full crowded online
game. The separate two-emulator regression covers synchronization, not worst-case
network performance. Music runs through the normal EX MIDI/SPI path throughout.

| Scenario | Before average FPS | After average FPS | Before worst ms | After worst ms |
|---|---:|---:|---:|---:|
| Floor 5 crowded | 25.62 | 25.97 | 62.67 | 62.39 |
| Floor 5 crowded + remote sprite | 24.64 | 24.64 | 65.26 | 64.97 |
| Floor 10 crowded | 25.93 | 25.93 | 60.46 | 60.28 |
| Floor 10 crowded + remote sprite | 24.75 | 25.07 | 61.83 | 61.62 |
| Floor 10 ordinary camera sweep | 30.03 | 30.03 | 35.94 | 35.78 |

The floor 10 camera sweep has two frames over 34 ms even without injected
crowds. Crowded sweeps have 15–17 misses per 32 views. Their averages conceal
substantial variation, and these adversarial packed fixtures are not ordinary
playthroughs. A universal 30 FPS claim is therefore not supported.

The larger remaining target is sprite rendering under heavy overlap and
close-up views. Wall batching saves roughly 0.2–0.3 ms on the worst crowded
frames, which cannot close a roughly 30 ms budget overrun by itself.

An isolated replay exactly reproduces the slowest frame: 1,860,560 cycles
(64.972 ms). The core scanout/audio/UART interrupt region uses 1,095,349 cycles;
all remaining work uses 765,211. Sprite column expansion plus outline drawing
alone uses 431,399 cycles (15.065 ms of exclusive CPU time), excluding generic
copy/clear helpers. This confirms sprites as the next major target.

## Reproduction and artifacts

`default/frame-budget-lines/validation.json` contains before/after comparisons,
miss counts and minimum nominal headroom. `seed-*` contains the original suite;
`stress-before-*` and `stress-after-*` contain the paired later-floor captures.
`two-emulator.log` records the multiplayer regression. Previous ROM/ELF/source
are retained in `default/wall-line-baseline/`.

Use `Tools/profile_frame_budget.py` with the environment described in
`WALL_OPTIMIZATION.md`. Add `COTD_FLOOR=5` (or 10) and `COTD_STRESS=1` for the
new fixtures. `COTD_CAPTURE_PIXELS=1` records framebuffer hashes. The fixture
checks compiled array sizes before writing them. For a single-frame instruction
profile, select `COTD_FOCUS_SCENE=crowded_two_player_render` and pass the index as
the final command argument. These fixture controls change debugger state only,
not production ROM instructions.
