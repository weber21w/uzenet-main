# Iteration 141: airborne integration and stack margin

Local build 13 replaces UpdateAirborneObjectPhysics with
tools/native_airborne_avr.S. It handles per-type speed/weight limits, fractional
X/Y integration, gravity clamping, screen wrapping, ceiling rebound, troll
capture/holding, object removal and the original death/spawn/wave callbacks.
KillBird and RemovePterry bookkeeping are included in the assembly path.

The original ceiling bounce negates the velocity bytes independently before
shifting twice; that behavior is retained. Calls are tail-called after restoring
Y when possible. Pterry removal restores Y before the C timer callback, then
halves the generated countdown. Only two registers are saved, with no permanent
scratch allocation. Unmapped alive-array indices retain the compact translator's
abort behavior instead of crossing the removed SRAM gap.

## Differential verification

The actual AVR instructions match retained portable C on 8,192 complete packed
RAM snapshots. Every case compares all 1,213 RAM bytes, CPU carry and callback
traces. Inputs cover all five types, velocity/fraction boundaries, airborne vs
grounded gravity, wrap removal, ceiling and troll heights, life signs, enemy/egg
counter wrap, and both demo/real pterry respawn timers.

The real C death-routine body and random respawn-timer code are retained in the
fixture. External spawning, score, life-check, sound and next-wave endpoints are
recording stubs, so this test verifies those call boundaries and ordering rather
than independently testing their unchanged implementations.

Assembly: 2,041,838 cycles; C: 6,190,161 cycles, a 67.0% reduction for this input
distribution. This is not a whole-game speedup measurement. Evidence:
default/native/airborne-assembly-verification.json.

## Stack storage

The even data alignment already left one unused byte after the video prefetch
guard. CPU carry now occupies that byte (0x09ED in the standard profile), with
an absolute linker alias and an assertion that the gap is large enough.
ColdInit initializes it before gameplay. It is separate from vram_guard at
0x09EC, which controller input updates; those controller writes cannot overwrite
carry. Isolated test builds retain the ordinary C carry variable.

This removes the separate carry allocation and recovers two bytes after linker
layout/alignment: fixed SRAM falls from 2,286 to 2,284 bytes, leaving 244 stack
bytes and retaining all 49 RAM tiles. All 13 rendering stress scenes now pass,
with at least 49 untouched stack bytes, zero pixel differences, no cadence
misses and no compositor overruns. This resolves the former one-byte guard
shortfall. Logs: default/native/assembly13-final-video.log.

## Network clock regression

The faster/smaller build exposed a previously timing-sensitive setup failure:
JoustNet_Pump sampled time on entry, then queued a request whose started time
was sampled later. A VSYNC between those reads made time-started wrap to nearly
65,536, falsely exceeding the 15-second timeout before the request transmitted.

The pump now refreshes time before checking the deadline. A host regression
forces that VSYNC crossing at ordinary time, millisecond-wrap and VSYNC-counter
wrap boundaries. It reproduces the false timeout when the refresh is removed,
passes with the refresh, and verifies genuine 15-second expiration still works.
Run tools/check_network_clock.py. Baseline build 9 also completed paired testing
while the pre-fix build 13 timed out before its first game step; shared firmware
was not modified.

## Final build

60,020 program bytes: 1,414 fewer than build 12, leaving 1,420 application flash
bytes free. Single-file UZE size remains 191,702 bytes with its full sound pack.
The exact ROM passes SD-to-SPI loading, dual sample playback, supplemental
effects and no-BL5 silent startup, with a 48-byte watched guard and maximum
two-cycle line deviation. Evidence: default/native/assembly13-final-audio/.

Paired testing of that exact ROM also passes: 105 matching completed states,
solo game-over restart, late join at frame 40, both-seat re-entry and quit.
Both peers have sound enabled, with zero UART errors, a 48-byte watched guard
and maximum two-cycle line deviation. Evidence:
default/native/network-room/20261026-192347/result.json. ROM SHA256:
ecb0d84abe6a92072fe5f2aa1e8d662f62930a373e177994d7a5806bf67bb093.

This build is local, not published. Hardware testing remains outstanding.
