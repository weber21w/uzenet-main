# Native CPU hangout wait

The `native-ai-hangout` development project binds `d_hang_out` and
`d_stance_pause` to the existing movement, ground-picture and native entry
code. It preserves the supported eight fighters, adds no persistent SRAM or
asset bytes, and remains over the application limit. It is not a release.

The source decrements its two-use hangout counter before drawing a duration
of 48 through 175 fields. Animation advances before the first sleep, followed
by beware, winner status, and facing checks. Each intermediate wake repeats
those operations. The final sleep returns directly through `d_reaction_exit`
to NORMAL without another wait-loop query. Incoming reactions cancel the
continuation. A facing change transfers to the existing native turnaround,
retaining the picture just produced by the wait.

`d_stance_setup` immediately displays the next eligible stance picture and
resets the animation countdown to one. Its first `next_anirate` displays that
same picture again before sleeping. A prior cursor at ANI_JUMP wraps to the
first picture; an eligible picture cursor is retained. This differs from
keeping the previous displayed picture or restarting every wait at frame zero.

The port represents the eligible next-picture cursor as a field offset in the
inactive movement threshold. Ordinary idle age identifies the next raw picture
word, including the final ANI_JUMP boundary. Nonstance process entries reset
eligibility. Backup's duck cursor is outside the stance list. The wait owns its
stance clock so FighterPose cannot advance it a second time. Movement and wait
ownership are exclusive, and the existing movement counter stores the duration.

`test_source_cpu_stance.py` executes the original `stance_setup`,
`d_stance_setup`, `init_anirate` and `next_anirate` bodies with explicit
translations of the original compiler's cast-lvalues. A restricted
picture/JUMP interpreter supplies frame advancement. Every supplied raw stance
list is checked to contain exactly linear pictures and its loop-back JUMP;
unsupported commands are rejected. Tests cover 106 raw cursor positions and
424 running stance phases across all eight heaps, including two loop cycles.
The original per-character rate table supplies the rates (6, 6, 6, 4, 6, 8,
6, 6 in exported roster order). The host checks can run with UBSan enabled.

`check_cpu_hangout.py` checks the linked AVR program against that source
oracle: 124 injected cases cover all eight fighters, both directions, both
visit orders, retained cursor phases, complete randomized durations and RNG
state, same-wake NORMAL return, turnaround transfer, threat and winner
boundaries, and incoming reactions. One final-wake boundary case shortens the
remaining counter explicitly. The preceding music-descriptor program is a
negative control: it fails the new fixture at its explicit 0xad hangout handoff.
Entry, turnaround, rendering, round-ending and audio gates remain separate.

This binds the neutral hangout process, not the complete defensive classifier.
Unsupported threats and winner transfer scripts still produce explicit
diagnostics. Reacting wait/backoff, numerous offensive and defensive leaves,
global source RNG ordering, natural full matches and original-hardware timing
remain unfinished. Measured rendering and visible input latency also remain
below the overall goal in some scenes. Deployment must use one fitting padded
`.uze` with the concatenated payload via packrom `dependency=`; split diagnostic
inputs must never be distributed.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_stance.py -v
```
