# Lix replay comparison

Run the host tools under Linux/WSL. They do not allocate console RAM or change
rendering resolution. A replay win alone is not a physics equivalence test.

The reference is Lix 0.10.36 at
`f1e805048fe439a4a0e9cc650c613713ababac8b`; the public
[replay corpus](https://github.com/SimonN/lemforum-replays) is pinned at
`6c1773851cf711441c8cafaf99dbf82856d18c82`. Reference source and assets:
[SimonN/LixD](https://github.com/SimonN/LixD). Its verifier instrumentation only
observes state after an update; it does not change physics.

Keep reference builds outside the Windows workspace, for example
`/tmp/megalemmings-accuracy`. Check out the two repositories there as `LixD`
and `replays`. Use the official portable LDC 1.43.0 Linux x86_64 compiler.
On Ubuntu 22.04, unpack these packages with `apt-get download` followed by
`dpkg-deb -x PACKAGE work/sysroot` (no system installation required):

```
dub ldc libphobos2-ldc-shared-dev libphobos2-ldc-shared98 libgphobos2
liballegro5.2 liballegro5-dev
liballegro-acodec5.2 liballegro-acodec5-dev
liballegro-audio5.2 liballegro-audio5-dev
liballegro-image5.2 liballegro-image5-dev
liballegro-ttf5.2 liballegro-ttf5-dev
libenet7 libenet-dev libdumb1 libopusfile0
```

From the MegaLemmings directory:

```sh
python3 tools/instrument_lix_reference.py /tmp/megalemmings-accuracy/LixD
python3 tools/build_lix_reference.py /tmp/megalemmings-accuracy \
  --compiler /tmp/megalemmings-accuracy/ldc2-1.43.0-linux-x86_64/bin/ldc2
sh host/build_replay_probe.sh
python3 tools/trace_lix_replay.py /tmp/megalemmings-accuracy 36 \
  /tmp/megalemmings-accuracy/replays/geoo/flowy/minimalism2-geoo-2024-02-03-172624.txt
```

The build helper supplies Ubuntu Allegro library aliases and explicit link
dependencies. These build recipe edits are separate from simulation code.
`reference.json` records source/replay commits, compiler, binary hash, verifier
hash, and D dependency versions. Portable compiler download:
https://github.com/ldc-developers/ldc/releases/tag/v1.43.0

`host/replay_probe LEVEL OFFSET REPLAY [MAX_TICKS] [dump] [--trace FILE]`
retains the existing summary and exit status. Use `--watch` in place of a
replay path to exercise the embedded solution. Trace rows describe state after
each tick; tick -1 is the loaded world. Actions are commands due that tick,
not a claim that every command succeeded; inspect `replay_failed` too.

The comparison uses source tick 60 as port tick 0, reflecting Lix's hatch
startup delay. It does not sweep offsets or modify event timestamps. Actor
positions are projected by floor division by two. State names are mapped to
the port's compact states, while animation frames remain raw diagnostic data.
Solid terrain is projected by OR over each 2x2 source cell, then hashed as
608x200 occupancy in 8x8 tile order with FNV1a64. This compares the complete
solid plane, not steel, trigger or visual planes. Source healthy actors and
port active actors have some deliberately different terminal-state lifetimes;
an active-actor difference requires inspection. Hash equality alone cannot
establish source-pixel collision equivalence.

The JSON report separates first position, direction, state, scoring, actor-set
and terrain differences. Projection losses, intentionally folded states and
physics errors must be distinguished before changing gameplay.

After a physics correction, `refresh_watch_proofs.py WORK CANDIDATE.DAT` tests
all embedded solutions. It preserves winning streams byte-for-byte, tries
original matching source replays at -60 only for failed entries, and requires
both engines to win before replacing one. Otherwise it removes the WATCH
entry. Geometry, music, and levels remain intact. Review the audit, install
the candidate, then run the host suite to verify the actual embedded streams.
The audit retains every previous stream as hex, including withdrawn ones.

`MegaLemmings_verified_solutions.json` contains source replay provenance for
32 current entries. The remaining retained custom Donkey Maneuver proof is
preserved in the DAT and the complete 33-entry validation audit. Rebuilding
from that source-only list alone does not reproduce the complete proof set.
Pass 112 removes that custom proof's unnecessary final Cuber command; the
two useful custom commands retain their existing timestamps. Its old/new
bytes and DAT hashes are in default/exit-accuracy-validation/watch-update.json.

For a complete actual-AVR comparison on the selected current CUEX build, use
`verify_current_cuex.py --emulator EXE --bootloader HEX --watch-level 36
--watch-trace TRACE`. The trace is host JSONL (optionally gzipped). This uses
normal selector navigation/WATCH playback and compares every physics tick's
counts and complete active actor fields. Only selector index/cursor seed data
is written; actor/terrain/replay/executable data is not patched. It verifies
emulated application flash against the selected ROM before running.
