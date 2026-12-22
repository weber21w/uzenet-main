# Iteration 148: egg pickup and player/pterry assembly

Local v1 development build 20 adds tools/native_pickup_avr.S, replacing
CheckPlayerEggCollision and HandlePlayerVsPterry. The native code is standalone
AVR assembly; portable C remains available for non-native builds and comparison.

Egg pickup scans slots 13 through 24 and handles only the first pickup. It
preserves direct collision, the grounded Y-5 probe, and the standing rider's
airborne Y-3, X+4/Y-3 and X+4/original-Y probes in that order. Failed probes
restore exactly the coordinates restored by C; successful probes retain their
adjustments for subsequent pickup and popup coordinates.

The routine preserves sound-before-removal ordering, hatch/rider enemy-count
updates, hunter hit/timer state, egg-count wrap, wave advancement, direction-
dependent bonus scoring, popup order and egg score progression. It rereads
object fields after callbacks and retains the original egg-score level across
the base popup callback before clamping table indices to three. Four saved
registers hold player/egg indices and transient coordinates/level; they are
restored before the final score tail call. No persistent scratch is allocated.

Pterry handling scans slots 12 down to 10, skips dead/defeated visuals and
handles only the first collision. The winning raw-Y band is the same three
wrapped byte values as C, and facing is compared as full bytes. Loss tail-calls
player death. Victory reverses player facing, clears both horizontal velocities,
plays sound, writes the defeated visual/fractions/frame, then tail-calls score
processing. Only the two slot registers are saved.

## Differential verification

Run:

    python3 tools/check_collision_assembly.py --modes pickup pterry --report-name pickup-assembly-verification.json

Both actual AVR fixtures pass, 8,192 cases each. All 1,213 RAM bytes, CPU carry,
return values, callback order and selected state at callback time are compared.
The native and reference paths include their own collision, scoring, death
and BCD implementations; sound/HUD/message/popup and wave-advance endpoints
are recording stubs. The wave stub can mutate direction/Y after pickup, and
the popup stub can change egg-score progression, checking fresh reads and
preservation of the level snapshot. Callback pointer registers are clobbered.

Cases cover both seats, all egg/pterry slots and egg states, every pickup probe,
failed restoration, multiple candidates, score-level clamping, hunter slot 10,
counter wrap, wave-clear calls, pterry win/loss bands and byte-coordinate wrap.

Pickup: 41,615,535 assembly cycles versus 50,990,529 C cycles (18.4% fewer).
Pterry: 14,691,918 versus 18,773,736 (21.7% fewer). These isolated AVR -Os
fixture timings include complete native/C callees and recording callbacks.
They do not isolate build-20-only savings or measure whole-game speed.
Evidence: default/native/pickup-assembly-verification.json and
default/native/assembly20-reference.log. Earlier unchanged collision/math
sections retain their prior pass evidence; this pass targets the two new roots.

## Build

Program: 56,712 bytes, 130 fewer than build 19, leaving 4,728 application flash
bytes free. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and 244 bytes for
stack. The single-file JOUST78.UZE is 191,702 bytes with the complete unchanged
129,750-byte sound dependency appended. ROM SHA256:
8f307f1fb3512419c320055504ad4da6d72fedd50966c248820c8b30343b4c5b.

## Runtime verification

All 13 rendering scenes pass the native video suite with cadence required and
the established deferred-bird profile allowed. Every source-pixel comparison
has zero mismatches in 29,440 visible pixels. Sync errors and compositor
overruns are zero, with at least 49 untouched stack bytes. Evidence:
default/native/assembly20-final-video.log.

Audio runtime passes SD-to-SPI loading, dual playback, supplemental effects
and no-BL5 silent startup, with a 48-byte watched stack guard and maximum
scanline deviation of two cycles. Evidence:
default/native/assembly20-final-audio/result.json.

## Multiplayer test startup ordering

The old test connected the host before booting the guest. It then paused the
host while the guest loaded its SD audio, stopping ESP keepalives. The faster
ROM could finish room setup early enough to be paused with a live session.

A private diagnostic copy of the server include logged the actual room-end
call site. Forcing the old order plus a 16-second guest delay reproduced the
failure: host phase was STEP before guest boot, and the server ended the room
from its existing 15-second peer-expiry branch after 24,730,027 microseconds
without host traffic. This was a test harness startup-order failure. Evidence:
default/native/network-room/20261026-220837/services/room.log and
default/native/assembly20-legacy-boot-probe.log. The saved published build 9
also completed the control run with 105 matching states:
default/native/network-room/20261026-213659/result.json.

The test now boots both consoles before connecting the host. It asserts that
the host remains offline at its title while the guest boots, and provides
--guest-boot-delay to exercise slow startup. Server timeouts are unchanged.
--trace-room-end instruments only a private generated test-server include.
Shared firmware and deployed services are untouched. A tentative client retry
workaround was removed after diagnosis; production networking is unchanged.
This diagnosis supersedes the unresolved test-startup note from iteration 147.

The corrected harness passes with an intentional 16-second guest boot delay
and the original production networking code: 105 matching completed states,
solo wave-1 restart, late join at frame 40 preserving host progress, both-seat
re-entry and quit. Both peers have sample audio enabled, with zero UART errors,
a 48-byte watched stack guard and maximum scanline deviation of two cycles.
Evidence: default/native/network-room/20261026-221517/result.json and
default/native/assembly20-final-network.log. Its ROM hash matches the original
assembly candidate that passed the rendering/audio checks, confirming the
tentative client workaround is absent. The existing network clock regression
also passes after restoring the original client code.

This build is local; the public download remains build 9. Shared firmware was
not changed. Physical hardware testing remains outstanding.
