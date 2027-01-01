# Native CPU turnaround

The `build/forming-lab/demos/native-ai-turn` development project binds the
`drone_entry` turnaround transfer to the existing human ground-turn picture
bank. It adds no asset bytes or persistent SRAM. The public/default Build5
remains separate. This program is still over the 61440-byte application limit
and is not a distributable release.

Original `d_turnaround_jsrp` checks facing, stops movement, selects ANIM_TURN,
initializes rate 2, then sleeps before its first animation call. Each wake
checks `d_beware` before `next_anirate`. END is tested immediately after that
call. All eight supplied MK3 raw scripts contain `[A, B, FLIP, A, END]`.

Consequently, field 0 retains the caller's picture. Fields 1/2 display A with
the original facing; fields 3/4 display B. Wake 5 flips facing and produces A,
then returns through `d_reaction_exit` to `drone_entry` in the same wake. There
is no final two-field hold. The next process may replace that final A before
it is displayed. If the opponent crossed back, entry starts a second turn
immediately, retaining that A. Facing follows the script's flip rather than
being recalculated at the end of the turn.

The existing six-row human bank contains `[A,A,B,B,A|FLIP,A|FLIP]`. CPU entry
retains the previous image for its first sleep, uses rows 0..3 on wakes 1..4,
and consumes row 4 when returning on wake 5. The CPU owns this clock, including
when winner status has disabled ordinary input. Before re-entry it refreshes
the current object picture, so the own-height query sees final A rather than
the preceding B. The normal entry handler captures it before clearing the
turn state. Incoming reactions cancel the continuation.

`test_source_cpu_turn.py` executes the unchanged original turnaround wrapper,
body, `init_anirate` and `next_anirate` functions. Restricted host glue decodes
picture/FLIP commands; `source_cpu_turn.recover` rejects other raw scripts.
The harness checks 96 sleep/interrupt traces and 16 already-facing returns,
and independently matches all eight existing picture banks to their raw
heaps. It does not reproduce the original scheduler or collision system.

`check_cpu_turn.py` checks the linked AVR program's pictures, facing and wake
boundaries, both process visit orders, cross-back re-entry, every beware
boundary, mid-turn winner status and incoming reactions. Its injected states
isolate this process; they do not prove natural CPU matches or shared global
RNG order. The prior charge checkpoint fails this fixture at its explicit
unbound turnaround diagnostic, 0xac.

These source C and supplied MK3 data checks do not establish retail UMK3 or
original-hardware equivalence. Turn requests from movement processes remain
explicitly unsupported, as do hangout/reacting waits, other defensive action
classes and numerous CPU leaves. The flash fit, full release checks and
remaining mechanics are separate work. Deployment must still use one padded
`.uze` containing its concatenated payload through packrom `dependency=`.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_turn.py -v
```
