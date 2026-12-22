# Iteration 154: pterry targeting, velocity and animation

Local v1 development build 26 adds tools/native_pterry_ai_avr.S. Standalone AVR
entry points replace SetPterryNormalVelocity,
SetPterryVelocityForChargingScreen, UpdatePterryTargetingAndVerticalVelocity
and ProcessPterryAIAndAnimation. The pterry's private altitude and target-search
implementations now reuse existing native routines. Portable C remains available
for non-native builds and independent comparison. Spawn/countdown, platform
response, defeated animation and top-level processing remain C in this pass.

The pterry C search differs from the bird search by preserving Temp60. The new
PterryFindBestTarget adapter saves that byte in one register across native target
search and restores it before returning. Search order, valid-state tests,
wrapped distance metrics, strict tie handling, selected prey and other scratch
writes match the pterry oracle. The altitude implementation shares the same
wrapped distances, snap threshold, tie rules and tables as the bird routine.

Normal and charging velocities retain the full direction-byte sign test, giving
signed speeds three and five. Vertical/animation processing writes the supplied
high velocity before handling delay. A live delay decrements and returns;
otherwise the original four-byte frame-adjustment table advances the frame,
the counter decrements and resets to three when negative, and delay reloads to
four. Frame and counter arithmetic wrap as bytes. These are leaf routines with
no saved registers. The frame table remains original flash data.

AI countdown decrements without searching while nonzero, supplying zero vertical
velocity. On expiry it reloads to two and searches. Missing prey uses altitude;
valid prey uses the original wrapped Y+2/Y+3 comparisons to select +1, -1 or zero.
One saved slot register survives search and altitude calls and is restored before
tail-calling animation. No permanent scratch storage is added.

## Differential verification

    python3 tools/check_pterry_ai_assembly.py

The fixture compares every packed RAM byte, emulated CPU carry and return values
with the pterry's own C implementation. Velocity and animation cover slots 10-12;
direct target search additionally covers all 25 object indices, both search
ranges, target-state filtering, empty scans, ties and byte-distance wrap.
AI cases exercise timer expiry, missing prey, altitude fallback and wrapped
vertical comparisons. Temp60 preservation is checked across every case.

All four suites pass 8,192 cases each (32,768 total), split into emulator
batches of 4,096. The AI comparison uses the pterry's own retained C search,
altitude and animation on the reference side.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Velocity setters | 307,200 | 487,424 | 37.0% |
| Animation | 423,072 | 954,896 | 55.7% |
| Target search | 1,552,234 | 3,798,248 | 59.1% |
| AI and animation | 1,251,892 | 3,237,649 | 61.3% |

These isolated AVR -Os timings include dispatch and previously converted
callees. They are not build-26-only savings, whole-game speedups or production
LTO measurements. Evidence: default/native/pterry-ai-assembly-verification.json.

## Build budget

Program size is 53,408 bytes, saving 284 versus build 25 and leaving 8,032
application flash bytes. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and
244 stack bytes (240 required). The normal build writes one 191,702-byte
JOUST78.UZE with the unchanged 129,750-byte embedded sound pack. No additional
RAM tile is claimed.

## Final runtime verification

All 13 rendering scenes pass with zero source/DAC pixel mismatches, no sync,
cadence or compositor-overrun errors. Minimum rendering stack guard is 49
bytes. Audio runtime passes with both voices and without BL5, including silent
play (48-byte watched guard and at most two cycles of line deviation).

The paired test passes 105 matching states, solo wave-one restart, late join
with host progress retained (63 transfer fields), both-seat re-entry and quit.
Both peers have sound enabled; UART errors are zero. Shared firmware is unchanged.
Verification: default/native/iteration154-verification.json. ROM SHA-256:
557ba6d51649df7af65452fe1ccca51cafe11a273944de60b12b3a2ef4dc1d25

Build 26 was verified locally and has not been published or hardware tested.
