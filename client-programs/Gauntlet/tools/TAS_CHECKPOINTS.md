# TAS discovery checkpoints

`check_tas.py --checkpoint-dir build/tas-checkpoints ...` saves a checkpoint
after each matching route arrival, at the first `MonstersTick` of the room.
Each checkpoint has a JSON manifest and a 128 KiB SPI image. Existing replay
options and full-run regression checks remain unchanged. This workflow covers
the single-player TAS, not restoring an active UART session.

Resume with `--resume-checkpoint build/tas-checkpoints/room-NNNNN.json` and a
larger `--ticks` endpoint. Use `--trace-actors-from NNNNN` for actor auditing.
Resumed reports are explicitly provisional and do not claim prefix regression
or frame timing verification. They still replay subsequent route transitions.

The current firmware loads the checkpoint's room normally, rebuilding the
renderer, audio state, CPU stack and pointers. Simulation fields are restored
by the explicit UART state table, resolved against the current ELF, and the
saved SPI image is restored verbatim. No reference actor/player state is
injected by the checkpoint restore. Checkpoints are restricted to room entry;
arbitrary mid-room snapshots are not supported.

Different firmware requires `--allow-checkpoint-migration`. The field names,
order and sizes must still match, as must reference and SD asset hashes.
This switch acknowledges that a code change may invalidate earlier state;
it does not establish equivalence. Changes to field semantics or nested
structures or SPI memory layout require updating `FORMAT` in
`tas_checkpoint.py`, even if sizes are unchanged. No CPU registers, return
addresses or flash pointers migrate. Use an immutable archived firmware/asset
directory; replay directories share SD assets through hard links.

Use checkpoints for exploratory fixes and extend toward the ending. Recheck
from the beginning at milestones and after completing the TAS. Validate
checkpoint changes by comparing uninterrupted and resumed player/clock state
and actor traces through a subsequent route transition. Visuals, audio and
cycle measurements after a restore are not certified by these checkpoints.

The current `reference.fm2` capture contains 30,531 pre-update samples and
stops on level 75 at a route screen. Percentages of this trace are not
percentages of a complete playthrough. The separate `build/tas/ending/`
capture from `published.fm2` reaches the original ending; it does not certify
native completion or continuity from the current trace.

The initial equivalence check passed through update 650 from the checkpoint
at 246: 403 player updates, 403 exact actor/queue samples, and the route at
589. `check_tas_checkpoint.py` repeats that comparison;
`check_tas_checkpoint_guards.py` checks manifest compatibility failures before
state writes. Reports are in `build/checkpoints-test/`.

Asset seed corrections: rebase_tas_exit_seed.py creates a new provisional
checkpoint only when changed files are LVL directories differing solely
at byte 506, with identical payloads, and those rooms were never visited
in the reference prefix. It preserves every saved SRAM/SPI byte and records
the original checkpoint and correction. The ordinary validator still rejects
changed assets. Arrival checks now compare exit slots before saving a checkpoint.
Old room-19844 and later checkpoints under results19279 contain the wrong
room-66 exit; use the newly generated move19974 checkpoints instead.
