# Native Kano-charge predicate and recovery clock

The `native-ai-charge` development project follows the entry checkpoint. It
binds `q_is_kano_charging` to existing input samples and low-kick timestamps,
removes the prior diagnostic gate, and advances CPU ground recovery from its
own continuation. The public/default Build5 is unchanged. This development
program still exceeds the 61440-byte application limit.

The original predicate checks three conditions: the opponent is Kano, the
current actor's logical low-kick button is held, and the opponent's last
low-kick-close age is at least 72 native 55 Hz ticks. The actor selecting the
pad differs from the actor selecting the timestamp. Both the UMK3 C source
and supplied MK3 executable confirm those roles. The supplied binary is not
UMK3 retail and does not establish unrelated UMK3 behavior.

The binding uses CPU seat 2's captured physical A button (the requested PS1
Circle/SNES A positional mapping) and seat 1's existing `mk_lk_stamp`.
`PsxElapsed` retains `get_tsl` behavior: unset timestamp zero returns 1920;
other timestamps use modulo-65536 subtraction. It does not require the
opponent's button to remain held. The predicate is pure; the decision graph
still controls when its anti-Kano probability roll occurs.

Previously the prototype stopped with diagnostic 0x90 whenever the opponent
was Kano and the CPU-side A button was held, before applying the age test or
finishing the applicable decision. That stop is removed from fresh-entry and
movement-arrival paths. Source-derived decisions now continue normally.

The predicate harness executes the unchanged original `q_is_kano_charging`,
`get_last_kano_charge` and `get_tsl` bodies. It compares 143,872 combinations,
including every 16-bit age in both actor roles, all threshold edges, unrelated
pad bits, zero/default and wraparound. A linked AVR model separately checks
2,688 complete `CpuSnapshot` calls over every CPU/opponent fighter, both
directions and poisoned own timestamps. The prior snapshot fails a positive
charge case. Real-game entry/arrival cases compare the full decision and RNG
state against original C, and physical-close cases verify that timestamping
precedes the CPU visit. A separate prior-ROM negative control demonstrates
the premature diagnostic on age 71.

CPU backup also owns its animation clock now. The ordinary `FighterPose`
ground clock pauses after winner status disables control; the source
`d_backup_jsrp` still completes its three two-field sleeps. The CPU advances
the row counter before pose snapshots and disables the human ground-vector
advance. Both current/collision and displayed snapshots use that owned row.
It still checks threats on wakes 2/4 and resumes at `hangout_check` on wake 6.
This keeps the first six fields correct when winner status changes during
recovery. Subsequent winner/reaction dispatch is outside this timing claim.
The prior ROM fails the same winner-timing fixture.

The new linked winner cases cover all eight fighters and both directions,
setting winner status on fields 1/3/5. They supplement the existing six-field,
crossing, threat-boundary and cancellation cases. The full native input-clock
model checks all 65,536 IRQ values, including queued lag and original rollover.

The complete live threat classifier, CPU turn/hangout/reacting waits, other
CPU processes and shared original RNG ordering remain incomplete. Natural
full-match and original-hardware parity are not claimed. No new asset data,
sprite artwork or runtime SD files are introduced; release packaging remains
one padded `.uze` with its concatenated `dependency=` payload.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_charge.py -v
```

The follow-on [CPU_TURN.md](CPU_TURN.md) checkpoint binds turnaround from
ordered entry, using the same raw pictures with the original sleep-before-
animation order and fifth-wake continuation. Its remaining limits are explicit.
