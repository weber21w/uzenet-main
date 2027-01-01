# Native CPU entry and short-posture recovery

The entry development checkpoint is `build/forming-lab/demos/native-ai-entry`.
It follows the rapid-punch checkpoint with ordered `drone_entry` dispatch and
the yielding `d_backup_jsrp` subroutine. The default/public Build5 remains
separate. This development program exceeds the application limit and is not
a distributable game build.

`cpu_entry.c` preserves the source order: normalize, winner, beware, stance
setup, facing, boss branch, own short-height query, optional backup, hangout
check, opponent reacting query, and attack. Queries are acknowledged at their
actual continuation point. Completing backup resumes at `hangout_check`; it
does not repeat normalization, facing or short-height tests. `stance_setup`
changes the animation cursor/rate without replacing the object picture. The
strict height comparison therefore uses the retained native picture and the
established threshold of 87.

The live threat classifier admits the port's non-jumping ground transitions
and ground high/low punch reactions. Source category 3 has null counters for
these nonattack states; category 7 has no counter table. Both ground punch
reactions set `ACT_PUNCHED` (0x509), whose counter is null. That is distinct
from `ACT_REACTING` (0x503), the exact value queried by `q_is_he_reacting`.
Other threat/reaction classes remain explicit unsupported handoffs. The query
is sampled again after backup, when the opponent may have changed state.

The hangout check skips RNG when difficulty exceeds 4 or no hangouts remain.
Otherwise it calls the original 200/1000 probability. `d_init` initializes two
hangouts. Selecting `d_hang_out` still hands off before its body; its wait and
counter decrement are not yet bound. Its source duration helper is verified
as 48 through 175 fields. The current ROM compiles difficulty to fixed Normal
(native column 4); portable tests cover the other source difficulty values.

Backup reuses the existing reverse-duck rows. It displays the third, second
and first duck pictures for two fields each, checks threats on wakes 2 and 4,
and returns on wake 6. It does not check facing again before continuing at the
hangout check. CPU ownership prevents the human ground-vector return from
running during these sleeps. An incoming reaction cancels the continuation.
It leaves ordinary buttons disabled without setting PM_SPECIAL or M_NOBLOCK.

The host harness executes the unchanged original entry, hangout-check and
chance bodies. It covers all 256 predicate/transfer combinations, 3,300
hangout checks with RNG state, and 2,048 duration checks. The backup harness
executes the original body with four explicitly checked adaptations of old
cast-lvalue expressions into 32-bit heap byte offsets. Across the eight raw
heaps, it verifies the six picture fields and both threat-transfer points;
every reused bank image is checked against its raw heap picture ID.

Linked-game gates cover 192 entry calls, 112 backup cases, and the prior
rapid-punch, native-box, ordinary-dispatch and human-punch regressions. These
are injected process and geometry cases with source oracles, not natural
full-match or original-hardware parity evidence. Entry cases check that
winner precedes threat, threat precedes facing, facing precedes posture, and
posture precedes hangout RNG. Backup cases include crossing after its last
threat check and interruption in both owner orders.

Remaining entry work includes the complete live action map/counter processes,
turnaround, hangout and reacting waits. The source turnaround sleeps before
`next_anirate` and tests END immediately afterward; its return timing must not
be copied from the human `mframew` turn. Stance waits also preserve eligible
animation cursors while resetting the animation counter. Full RNG ordering,
other CPU primitives/scans/recovery and release verification remain separate.

The next pure classifier has source and supplied-MK3 evidence in
`source_cpu_charge.py`: the current actor selects the pad, while the opponent
selects the low-kick timestamp; elapsed native time must be at least 72 ticks.
That predicate has not yet replaced the prototype's diagnostic Kano gate.

The follow-on [CPU_CHARGE.md](CPU_CHARGE.md) checkpoint binds that predicate
and moves backup's clock into the CPU continuation, including recovery across
a winner-status change.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_entry.py -v
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_backup.py -v
```
