# Current integration: SFA2 SPI video, ADPCM and UzeNet

Normal default/Makefile includes platform/build.mk. It builds custom video mode
0 from platform/sfa2. Mode 748 and the foreground PCM experiment are obsolete;
do not resume work on those backends.

## Validated result

Final ROM SHA256:
167175383cc0f3e6467d777277ad3ed3b77a75405d43d95001bdc77f9aa54df8

The full-music build uses music/effect gains 64/88/88, proving output bounds
8..245 for every sample triple. Linked mixer/headroom, complete streaming loops
and AVR audio/gameplay checks cover this hash. The cropped-view build
passes build/network-room/20261027-064421/results.json: five distinct settled
states across 320 updates, including frame wrap and joining from the title.
Both consoles report zero music underruns. build/network-validation-summary.json
verifies current-ROM identity, progression and distinct state contents. The
preceding full-music build passed three corrected sessions totaling 1,472 updates;
those are historical evidence for build 2, not this graphics build.
The harness removes the current breakpoint while stepping and requires exactly
64-frame advancement at every check. Earlier results, including 221938, counted
repeated stops at one breakpoint; their 320-update coverage claim is withdrawn.
Sequential-boot emulator tests intermittently failed with UE_BACKEND before
match updates, including prototype crop tests. The latest harness boots both
consoles in paired batches instead of pausing one throughout the other's SD
boot, which accumulates real-time Room beacons behind its UART. This run passes;
the earlier failure's root cause remains unconfirmed.

- Cropped view: 61,424 flash bytes; 3,416 static SRAM bytes; 680 bytes remain for stack.
- SFA2 normal SPI raster/UART slots, three-lane ADPCM mixer and lookup tables
  are copied locally with provenance in platform/sfa2/upstream.json. Only the
  asset-specific error raster was removed. Display is 160x128; original logical
  gameplay cells are unchanged. SFA2-style per-buffer pose history and fused damage spans restore
  BG, blend every intersecting actor in draw order and write each span once.
  Both fighter poses, the head and gnome stay cached; unchanged actors are retained in each buffer.
- SFA2 Petit FAT replaces the legacy sdBase loader. The compatibility variable
  barbUzeFirstSector is now an archive readiness flag (1), not a physical sector.
- All 24 effects / 202,436 decoded samples match the converter oracle through
  SFA2 lookup tables. Compressed FIFO, two lanes, replacement/halt are checked.
- 864 linked mixer instruction cases pass: all 90 ADPCM2 states, saturation,
  reset, empty/full and wrap. HSync body is 240 cycles; no ISR SPI accesses.
- build/startup-check/results.json: title/start, 68 AVR game/camera fixtures and an
  actual round-intro PWM capture pass. Both SFX underrun flags are zero.
- Corrected Room tests use two AVR ROMs through private local mutual-TLS
  services. Both consoles report zero music underruns across the checked span.
- Original-source gameplay regression suite and 1,536 mock-transport rollback
  windows also pass.
- Independent pixel oracle: 15,768 single-sprite cases plus 1,800 alternating
  buffer histories, including overlap, removal and palette/facing changes.
- Elapsed-field scheduler follows SFA2 Advance()'s timing model. Physical input
  is restored at each catch-up iteration before canonical network pads replace
  it, preserving the held START+SELECT latch. Scene-load catch-up is bounded.

## Design

Four predicted frames, eight 256-byte snapshots at SPI 0x1F000, shared seed,
canonical pads, settle/repair/replay, CRC32 every 64 steps and scene barriers.
The sound bank occupies 0x10000..0x1C5B1 (exclusive), below snapshots. Standard
128 KiB SPI RAM is sufficient. START+SELECT on controller 1 joins/leaves.

Foreground producers fill compressed SRAM rings from SPI, including during
network waits. SFA2 mixer/three.s decodes/mixes in the interrupt without SPI.
The music lane plays foreground-synthesized PCM4 from all three complete C64
scores, replacing the ADPCM4 decode slot with equal-cycle padding. Three
pulse/saw/triangle voices and PC-prepared envelopes follow the CIA cadence.
SD control data streams through an 8 KiB SPI ring; total SPI reservation is
112,495 / 131,072 bytes. See docs/sid-prototype.md.
Replay suppresses play/halt callbacks. Scene loads are deferred until settled
input and peer barriers. Fence payloads wait until a retry releases its buffer.

UART uses SFA2 scanout slots and NetworkUartBlank in a generated kernel copy.
No normal USART interrupt or shared-kernel edits are used. tools/prepare_sfa.py
shares game and pose routines from Barbarian.c into default/sfa/game.inc and
render.inc. Game-source hash is recorded in default/sfa/game-source.json.

## Test details and remaining work

The old Mode 748 first-grant failure is historical; failed evidence remains in
build/network-room/20261026-180508. Do not mistake it for the current ROM. A
subsequent harness issue was fixed by masking the debugger PC flag bit before
comparing breakpoint PCs: consoles were parked at a successful checksum point.

Run tests/check_network_room.py --emulator PATH --checks 5 using a Linux CUzeBox
supporting --headless / --api-port and current UzeNet core. The private test
binary is build/network-emulator-src/cuzebox-current. Override helper locations
with --support / --api-tools. Tests use loopback and throwaway certificates;
no production accounts, ESP settings or external checkouts were modified.

Physical consoles, loss/jitter, long matches and cancellation during failures
still need testing. With SID enabled, the current compositor/scheduler records
499 ticks over 600 fields of physical movement/attack input, with zero video
deadline misses or audio FIFO underruns. It draws 47 changed images and retains
504 unchanged images: 55.1 scene evaluations/sec. Input/AI/
collision and full match progression still require source auditing; HUD and
frontend remain incomplete. Music is optional for Amiga fidelity; the available
C64 scores play approximately; SID filters remain unimplemented. Preserve
original rules while optimizing.

Walking smoothing is renderer-local. It adds no fields to BarbarianState and
no bytes to rollback snapshots or SPI reservations. No-simulation renders hold
the current walking position; rewinds and scene changes reset the filter.
The native game suite still matches 2,642,784 logic passes and ordered sounds;
1,536 mocked rollback comparisons pass. The two-console sessions cited above
belong to earlier releases. The ending build passes five distinct settled
state checks in each of two sessions over 640 updates, including checksum-frame wrap and zero music
underruns. Some attempts time out at the backend ticket handshake before any
gameplay checksum; the intermittent failure remains under investigation.
The canonical state is now 133 bytes, including the Amiga round-clock fraction. Timeline caches and ending-buffer tags
are renderer/runtime state and are reconstructed outside rollback snapshots.
