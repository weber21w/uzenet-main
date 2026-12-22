# Local build 106: 56 RAM tiles

The default automatic stack reserve is now 176 bytes instead of 240. Those
64 bytes provide two additional 32-byte RAM tiles, increasing the pool from
54 to 56. Fixed SRAM remains 2,128 bytes; there is no extra persistent state.
Application flash remains 61,298 bytes, leaving 142 free. Audio and score
sectors appended to the single 187,904-byte ROM are unchanged.

This is a deliberate reduction in stack headroom. The former 48-byte test
guard was a development policy. This profile uses an explicit 16-byte minimum
guard and records the actual high-water mark rather than treating 150 bytes
as an unverified assumption. The largest observed stack use remains 150,
leaving 26 untouched. These are emulator measurements, not a proof covering
every possible execution or physical hardware.

`tools/stack_probe.py` runs the application to `main`, after BL5 and C startup
have finished but before the SD/audio loader. It fills only the unused stack
through SP, preserves live return addresses, installs write watchpoints on the
guard, and reports peak use plus untouched margin. Attract, audio and paired
networking tests retain the probe through their complete test runs.

The real startup tests exercise BL5 with 128 KB SPI RAM, missing SPI RAM, and
missing BL5. Sample loading peaks at 69 stack bytes; synth startup/gameplay
paths peak at 142–144. Attract and stressed rendering peak at 150. Networking
results, including both consoles' complete stack measurements from main,
are retained in the verification manifest.

The synthetic stress fixture also needed an addressing correction. CUzeBox's
4096-byte SRAM array wraps AVR addresses above 0x0fff. Packed bird flags and
game-state save/restore now apply that wrapping consistently. This affects
the test harness, not the ROM. Stress metrics from older fixtures are not
directly comparable. The independently reconstructed source-pixel comparison
uses the correctly wrapped game state as well.

The full-pool pixel oracle now automatically captures the scanout following
a logged full-pool composition, instead of assuming the old 54-tile fixture's
field 92. All 56 distinct destination cells and slots 0–55 are checked, with
no background allocations consuming those slots. Both SPI and synthesized
audio configurations pass this check.

Verification commands use `--stack-guard 16` explicitly; the test tools retain
their conservative 48-byte default for older profiles. Results are recorded
in `default/native/iteration236-verification.json` and archived alongside the
ROM in `default/native/iteration236-build106`.

The video suite covers 9,220 fields including the synth full-pool case, with
no sync failures, compositor overruns, cadence misses, retained-image failures,
or source-pixel mismatches. Worst preparation is 79,275 cycles; worst composition
is 100,982. Actual-ROM tests exercise two-player wave-20 attract, ordinary
wave-one startup, late join, prediction isolation, player names, BACK and QUIT.
All 19 synthesized effects are checked in both missing-BL5 and missing-SPI
startup configurations.

Build 106 is local only. Publication remains build 59. Shared kernel and
firmware files are untouched. To build the previous conservative memory
profile, use `make STACK_RESERVE=240` in `default/` (automatic sizing gives
54 RAM tiles).
