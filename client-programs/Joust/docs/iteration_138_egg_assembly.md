# Iteration 138: grounded eggs and hunter spawning

Local development build 10 replaces grounded egg control flow with
tools/native_egg_avr.S. This covers countdown wraparound, difficulty/capacity
gates, wiggle timing and sound requests, rider-on-shell transition, platform
direction lookup, dead-bird selection and hunter initialization. It uses
generated compact RAM offsets and no new persistent storage.

The C wrapper still handles inactive eggs, falling physics and slipping.
Portable C retains the complete reference path for tests. Converting the
physics call boundary alone increased flash substantially, so that group is
deferred until its cooperating routines can be converted together.

Verification executes the production instructions and the retained C in an
AVR emulator on identical snapshots: 8,192 cases, all 1,213 packed RAM bytes
and sound requests compared per case, zero mismatches. Cases cover all ground
states, zero/one/255 countdown boundaries, signed high-byte boundaries,
difficulty and enemy limits, dead-bird slots, all seven platforms and both
inclusive/exclusive platform edges. Tests use real C hunter creation as the
independent reference for the assembly spawn path.

Cycle totals for this test distribution: assembly 569,341, C 1,059,428 (46.3%
lower). This is a routine benchmark, not a claim of 46.3% whole-game speedup.
Build 10 uses 61,418 flash bytes (eight fewer than build 9), 49 RAM tiles and
242 bytes stack space. The UZE still embeds the complete sample pack.

Evidence: default/native/egg-assembly-verification.json. Run
tools/check_egg_assembly.py after building; it uses the headless video_check
runner built by tools/check_native_video.py. No hardware verification yet.

Full-scene normal/landing/hazard checks report zero pixel mismatches, no paced
field misses and no compositor overruns. The hazard test exits nonzero because
its untouched stack guard is 47 bytes, one short of the 48-byte test target.
Rebuilding the published build 9 source and running the same test reproduces
the identical 195-byte high-water mark and 47-byte guard. This is an existing
shortfall, not resolved or masked by this conversion. Logs are retained as
default/native/egg-baseline9-video.log and egg-build10-video.log. The runner
adds that guard failure to its combined bad counter before printing
bad_sync_frames=1; this is not a separate observed sync failure.

Build 10 is local; the published build 9 is unchanged.
