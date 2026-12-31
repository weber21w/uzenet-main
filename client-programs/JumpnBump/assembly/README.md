# Native assembly production

Build 55 defaults to `JNB_ALL_ASM=1`. Every project object in that production
link is assembled from native AVR sources; no project C frontend or LTO bytecode
is used. The existing AVR startup/arithmetic/memory runtime libraries remain.
C files are retained for differential tests, configuration variants and provenance.

The final C-to-assembly step preserves AVR GCC 7.3.0's existing instructions
and data, including its cross-file LTO decisions. It is a compiler-derived
baseline, not a claim that every routine has been hand optimized. Before any
hand edits it reproduces the complete build-54 ROM byte-for-byte. The audit
replays that check against the retained build-54 ELF's entire flash image.

| Source | Responsibilities |
| --- | --- |
| `game.s` | Boot/title/menu, main loop, remaining gameplay/render/HUD orchestration and game assets |
| `mode.s` | Remaining camera/map/compositor setup and generic routines |
| `video.s` | Mode initialization, video callbacks and utility APIs |
| `audio.s` | Asset loading, stream selection, audio refill orchestration |
| `support.s` | Remaining kernel setup/utilities, UART/lobby/service/replies, boot FAT/SD access |

Build 72 also links native `gameplay/jnb_ui.S` (START/BACK/QUIT and incoming
chat, including `jnb_leave.inc`) and `gameplay/jnb_text.S` (incremental HUD
text and score-strip restoration). The text replacement leaves the first
two HUD cells and their edge caches intact. The private kernel only exports
its existing vsync counter; no interrupt instructions change for the UI.
The canonical renderer uses losslessly packed four-bit rabbit material IDs
and shares identical spring table frames. Generic/C reference asset layouts
remain byte-based. See `tests/features72_measurement.json` for the exact
ROM, 45-object native audit and 32,000 zero-miss emulated rendering updates.

Existing hand-written gameplay, compositing, scanline, mixer and transport
assembly remains in its original directories. `production.mk` replaces the
eight C-derived objects with five native units, retaining link order. Each unit
can now be edited directly. The release metadata uses an assembler symbol from
`official-rom.json`, rather than embedding a stale build number.

This snapshot supports the canonical ATmega644, private kernel, Mode-18,
Uzenet, audio, 36-tile, eight-bit-controller profile recorded in `BASELINE.json`.
The build validates flags and embedded asset/layout hashes before assembly.

Build 73 adds `gameplay/jnb_butterfly_motion.s`, bringing the native link to
46 objects. Motion follows the SDL acceleration/rebound behavior with
compact fixed-point precision and an independent visual seed. Its state
uses 20 SPI bytes and no persistent AVR SRAM. The compositor prepares row
destinations once, and the text renderer unpacks lossless 15-bit glyphs.
FMULS replaces the SFX scaling table with exact arithmetic. See
`tests/butterfly_motion_measurement.json` for source provenance, the
100,000-case motion model, 32,000 zero-miss emulated rendering updates and
the exact limits of this adaptation. Build 73 remains local.
An incompatible profile fails with an explanation; it does not silently use
old constants. Explicit reference/variant builds use
`make -W Makefile JNB_ALL_ASM=0 all` in `default/`. Restore production with
`make -W Makefile JNB_ALL_ASM=1 all`. Host tests still compile reference C.

Do not regenerate these files over hand edits. The one-time importer deliberately
refuses an existing assembly directory. Bootstrap provenance is retained in
`tests/build/assembly55-bootstrap.log`; native post-LTO output was captured with
`JNB_ALL_ASM=0 JNB_SAVE_TEMPS=1`. `BASELINE.json` records imported emission hashes,
reference C hashes and the resource/layout profile. See `LICENSES.md` for notices.

Two hand changes in `audio.s` follow that baseline: bound the 32-bit remainder
comparisons using the known 64-byte block maximum, and advance a destination
pointer while writing silence. They retain zero-length and unsigned-wrap
behavior and add no SRAM or stack. They save 22 flash bytes. Actual AVR tests
compare complete ring/workspace/state output, callback order and arguments,
requests and ABI against the original baseline over 4,096 cases with a real
timer ISR. The test's SPI callbacks model memory and are not a real-bus benchmark.

Checks: `tools/audit_assembly_link.py`, `tests/run_stream_asm.py`,
`make audio-test`, the
existing render deadline sweeps and `tools/summarize_native_assembly.py`.
The production migration does not itself repair the existing live-room E1 error.

Build 57 restores the previous 17-clock bulk write spacing and final CS hold
through `tools/build_spi_bulk.py`. Build 56's 16-clock version is withdrawn:
emulator passes did not establish hardware suitability. The entire program is
byte-identical to build 55 apart from release metadata. The SPI byte/ABI tests
include real timer ISRs and now reject writes/CS holds below 17 clocks.
See `tests/spi_hardware_restore.json` for the restoration proof. The earlier
read-ahead pipeline remains discarded because interrupts can lose receive data.

Build 58 adds an exact 256-byte flash scaling lookup in `audio/jnb_mix.s`.
The maintained imported units in this directory remain unchanged. The original
import audit can restore the retained build-57 mixer using
`--baseline-mix-source tests/build/assembly58-reference57/jnb_mix.s` when replaying
the original build-54 flash image. See `tests/sfx_lookup_measurement.json` for
the PCM/ABI/SPI checks and matched current-CUEX host deadline measurements.

Build 59 specializes `game.s`'s HUD body for its arena-map caller. The retained
scalar reference is `gameplay/jnb_hud_score_ref.c`; its native local labels use
the `Lhud59_` prefix. The optional decoration body is maintained native emission
in `gameplay/jnb_butterfly.s`, with a hand-written hot-head refresh helper.
The canonical primary dispatcher is rabbit-only; explicit generic profiles
retain the general compositor. The reference C profiles are unchanged.
`gameplay/BUTTERFLY_BASELINE.json` records inputs and generation flags.

To replay the original import after these game-specific changes, add
`--baseline-render-directory tests/build/butterfly59-reference58` and retain
`--baseline-mix-source tests/build/assembly58-reference57/jnb_mix.s` to the audit.
The production link has 42 native objects; the original build-54 flash replay
still passes. See `tests/butterfly_measurement.json` for the complete evidence.

Build 60 moves the kernel startup bodies, I/O table and UART transmit hook into
hand-maintained `kernel/startup.s`, `io_table.inc`, and `uart_tx.s`. They are
included from `support.s` at their original positions; explicit Makefile
prerequisites cover these raw assembler includes. To replay the original import,
also pass `--baseline-support-source tests/build/kernel60-reference59/support.s`.
The active private kernel is pruned to 16 files, with unused upstream sources
archived outside it. Production remains 42 native objects. UART enqueue saves
3/4 cycles (accepted/full), startup saves 149 cycles, and flash saves 14 bytes.
See `tests/kernel_cleanup_measurement.json` and `kernel-reference/README.md`.

Build 61 aligns `game.s`'s nine material frames to 16 bytes and hand-optimizes
`m18_blit.s` to step the source low byte inside each clipped row. The source
asset and generator declarations match the native alignment; the linked build
checks that contract. The generic option-off blitter instructions/relocations
remain identical. Original import replay also restores the blitter with
`--baseline-blit-source tests/build/asm61-reference60/m18_blit.s`.
The matched profile saves 1,001.13 blitter cycles/update, with 36 fewer flash
bytes and no new SRAM/stack. See `tests/source_row_measurement.json`.

Build 62 combines the collector's dimension range checks and reuses the biased
sizes for inclusive clipping bounds. It preserves all 1..16 shapes, invalid
descriptor handling and both rectangular/opaque modes. Matched profiling saves
776.17 exclusive collector cycles/update and 20 flash bytes, with no SRAM/stack
growth. Original import replay also accepts the repeatable
`--baseline-native-source OBJECT=SOURCE` option; for this change use
`m18_collect.o=tests/build/collect62-reference61/m18_collect.s`.
See `tests/collect_bounds_measurement.json` for the complete evidence.

Build 63 adds handwritten `gameplay/jnb_bot_nav.S` and generated packed route
data. `JNB_BOT_NAV` defaults to the native profile; reference builds retain the
old direct-pursuit policy. Existing bot arrays carry route lifetime, waypoint,
rival and seeded route preference, with no new persistent SRAM. The graph
contains 28 anchors and 99 physics-probed directed actions in 463 bytes.
Native production now links 43 assembly objects. Original import replay also
restores `jnb_bot.o` from `tests/build/bot-nav63-reference62/jnb_bot.S` with
`--baseline-native-source`, and removes the new policy object with
`--exclude-native-object jnb_bot_nav.o`. The full replay passes.
See `tests/bot_navigation_measurement.json` for differential tests, navigation
timeouts, deterministic replay, CPU budgets and rendering deadlines. Flash is
61,436 bytes with four application bytes remaining; SRAM remains 3,871 bytes.

Build 64 bounds nearest-anchor scanning at its first zero score, shares
player-pointer setup, uses relative bot calls and bit-conditioned shifts, and
removes a redundant helper jump. The route policy recovers a held horizontal
direction when grounded with full 16-bit zero velocity. All 265,280 AVR
nearest/policy/helper cases pass; worst headless simulation cost falls from
13,337 to 12,516 cycles. Navigation gains are small and some routes regress;
the expanded ten-seed result is 7,737/7,840 completed targets, versus 7,726.
Production remains 43 native objects with the same original-import replay
arguments. Flash is 61,434 bytes, six free, and SRAM remains 3,871 bytes.
See `tests/bot_recovery_measurement.json` for current-source provenance,
navigation limits and the 24,000-update rendering check.

Build 65 changes navigation data only: move spring-side bank anchor 24 eight
pixels left and regenerate its physics-probed graph. Count stays 28 and data
stays 463 bytes. Machine instructions and all other flash data match build 64,
apart from release metadata; 124 flash bytes differ. Frozen-location movement
tests show 140 -> 75 timeouts over 10,976 trials, including four fresh seeds.
Some routes regress. All 265,280 AVR cases, 24,000 render updates and native
link/import replay checks pass. Production remains 43 assembly objects,
61,434 flash bytes and 3,871 static SRAM bytes. The original-import restoration
arguments remain unchanged. See `tests/bot_waypoint_measurement.json`.

Build 66 disables 39 alternate-route flags to bound all mixed-choice graph
paths toward a fixed goal to 1.5 times shortest estimated cost; 331 choices
remain. Primary choices, positions and actions stay unchanged. Independent
linked-data validation checks the bound for all 784 pairs. Mean capped
navigation ticks improve 1.38% over 14,112 trials, with unchanged aggregate
completion and some individual regressions. Only 38 flash bytes change,
inside routes and build metadata; every machine instruction is unchanged.
Flash/SRAM remain 61,434/3,871 bytes. All 265,280 AVR cases, 24,000 render
updates, native link/import replay and browser checks pass. See
`tests/bot_route_cost_measurement.json` for the measurements and limits.

Build 67 moves the icy-platform anchor eight pixels right and regenerates
data only. Production machine instructions remain identical to build 66;
count/data size stay 28 waypoints/463 bytes. The mixed-choice cost bound
continues to pass. Fixed-location timeouts improve 119 -> 82 over 17,248
trials, with individual regressions and a 0.44% increase in capped mean ticks.
All 265,280 AVR cases, 24,000 render updates, native link/import replay and
browser checks pass. Flash/SRAM remain 61,434/3,871 bytes. See
`tests/bot_icy_platform_measurement.json` for measurements and limitations.

Build 68 replans a stale walking intention in water while retaining committed
swim jumps. Timeout improvement is small, 84 -> 80 over 20,384 trials, with
individual regressions. New water branches cost eight bytes; folded tagged-Y
arithmetic, a T-bit fresh-plan marker and omission of redundant nearest-ID
initialization recover six. Linked validation checks T-helper and mixed-X-
parity contracts. All 330,816 AVR cases pass. A new simultaneous-decision
fixture measures the added wet-walking CPU cost: worst combined scene is
13,516 cycles without interrupts. All 24,000 renderer updates, browser,
native link/import replay and private-kernel checks pass. Flash is 61,436
bytes, four free, with SRAM unchanged at 3,871. See
`tests/bot_water_recovery_measurement.json` for evidence and scope.

Build 69 moves the left-shelf waypoint eight pixels right and regenerates
data only. Instructions stay identical to build 68; waypoint count/data size
remain 28/463 bytes. Fixed-target timeouts improve 99 -> 88 over 23,520
trials, including four fresh seeds, with individual regressions. Cold-decision
CPU cost rises, while the worst measured simultaneous scene stays at 13,516
cycles without interrupts. All 330,816 AVR cases, 24,000 render updates,
browser and native link/import replay checks pass. Flash/SRAM remain
61,436/3,871 bytes. See `tests/bot_left_shelf_measurement.json` for the limits.

Build 70 replaces the nearest-waypoint loop's increment/compare/branch
with decrement/branch and converts the best countdown back to its original
ID at return. It preserves function size and all route data. Exhaustive
matched AVR timing reduces mean nearest cost 641.55 -> 616.02 cycles and
maximum 711 -> 684; 256 early exits are one cycle slower. All 330,816
functional/ABI checks pass, and 23,520 navigation traces match build 69.
The 49,152-scene simultaneous input/physics sweep reduces its worst
combined peak 13,516 -> 13,357 cycles without interrupts. This is not a
rendering/FPS measurement. All 24,000 rendering updates, browser and native
link/import/private-kernel checks pass. Flash/SRAM remain 61,436/3,871.
See `tests/bot_nearest_measurement.json` for evidence and limitations.

Build 71 removes Y stack saves from the bot hold helper with sequential
scratch X pointers and retains its state read. Live enabled calls save 7–9
cycles; disabled calls stay unchanged. Simpler driver pointer setup and
bounded valid-slot products remove additional instructions. The three
edits recover 14 flash bytes, leaving 18 free, with SRAM unchanged at 3,871.
All 330,816 scalar/ABI cases, 524,288 before/after hold comparisons and
23,520 navigation trace comparisons pass. The worst simultaneous headless
input/physics scene falls 13,357 -> 13,323 cycles (0.25%). All 24,000 renderer
updates, browser and native link/import/private-kernel checks pass.
See `tests/bot_hold_measurement.json` for evidence and scope.
