# Native reacting wait, retreat and movement turnaround

The `native-ai-retreat-corner` development project continues the verified
hangout implementation. It reuses the native entry graph, movement, Run,
ground-picture, physics and turnaround code. The program remains oversized;
it is not a distributable release. The public/default Build5 is unchanged.

MKDRONE's `q_is_he_reacting` tests exactly `ACT_REACTING` (0x503). It does not
test the general reacting flag. Admitted human ground high/low kicks, duck
punch/kicks and elbow/knee reactions retain that action through their sleeps.
Ground high/low punches instead set `ACT_PUNCHED` (0x509). Both action classes
have null entries in `counter_unrelated`, so their beware calls consume no
counter RNG. Unverified reaction classes stay explicit. In particular,
`ACT_AIRPUNCHED` is 0x619, not the ground-punch action.

The PS1 scaling macros matter: `SCX(0x60)` is76 native pixels, `SCX(0x80)`
is102, and `SCX(0x50)` is64. An earlier preparatory audit used unscaled96/128
distance literals; that audit was corrected before these paths were bound.
At distance76 or greater, `d_wait_finish_react` enters `stance_wait_no(96)`.
It sets up the stance cursor/rate, advances animation, checks beware and
queries the exact reacting action before its first sleep. Predicate-clear
returns to NORMAL on that same wake. Timeout returns after96 sleeps without
another loop query. The loop has no winner or facing query.

Below76, the source faces the opponent and starts a backward walk. It retains
the current object image for the first sleep. Each wake advances the backward
animation at rate5, checks beware, tests the absolute distance to both stage
edges, then tests distance to the opponent. It returns strictly above102 or
after64 sleeps. The distance break precedes decrementing the duration. A
continuing iteration checks facing before its next sleep. Velocity is the
original backward walk value, plus/minus0x1ccc0 in native16.16 coordinates.
The existing eight backward-picture banks match the supplied heaps exactly.

`d_cornered` is an alias for `cornered_attack`, which chooses Run-close or
stalk-close through the existing source probability table. The retreat binds
that existing decision graph with its corner predicate forced true. This also
handles a nearby facing edge, where the ordinary behind-the-actor corner
predicate would be false. No new planner, probability table or asset is added.
The selected process retains the just-advanced backward image for its first
sleep and preserves the source RNG state.

Walking setup faces immediately. Running checks facing before its first sleep.
Both movement loops may transfer to turnaround after an animation wake when
the opponent crosses behind. Transfer stops requested and actual movement
before physics, preserves the produced object picture and facing, clears the
superseded movement continuation and enters the existing five-field turn.
Its final wake flips and returns to NORMAL without a final two-field hold.

Source-owned CPU continuations keep their own pictures until return or
takeover. A global round flag is not itself an animation command. Expanded
tests exposed a generic round-state picture selector overriding the wait's
stance even though its logic clock continued. The corrected selector and pose
dispatch preserve owned wait, retreat, movement and rapid-process pictures;
generic victory animation advances after ownership ends. Human and network
roles keep their existing ownership rules. Complete original winner-transfer
scripts remain separate work.

The scheduler source also distinguishes clocks. In the supplied NTSC source,
PAL_VERSION is0, process sleeps are unscaled dispatcher counts, and the main
loop waits on the VBlank timer. The paused-aware button timestamp is separately
scaled floor55/60. This supports retaining60Hz input/logic with the existing
native timestamp conversion. It does not establish original-hardware latency.

`test_source_cpu_reacting.py` executes original reaction bodies and the exact
reacting predicate:384 ground-action traces, all65536 predicate values and
all256 reaction-kind classifications. Animation/physical callbacks are
restricted host stubs; these traces establish action writes, not complete
reaction physics. `test_source_cpu_wait.py` executes the original wait,
backoff and retreat bodies over1125 scripted control-flow cases.
`test_source_cpu_backoff.py` executes original backward setup and anirate over
all eight supplied raw picture/JUMP lists and compares the reused banks.
The existing original-C stance tests cover106 raw cursor positions and424
running phases. All are included in the393-test source suite with UBSan enabled.

Live fixtures include218 wait/backoff cases and72 movement-to-turn cases.
They cover all eight fighters, both directions, process visit orders, full
durations, scaled boundaries, exact fractional motion, retained pictures,
source corner RNG, facing-edge priority, winner-state ownership and reaction
takeovers. Sixteen wait cases let the actual opponent reaction complete
without scripting its subsequent predicate, checking the one-visit ordering
difference. Other fixtures pin queried states at the CPU visit explicitly.
The broader current checkpoint also reruns entry, hangout, turnaround,
rendering, round-ending, music-loop and HSync gates. These are injected
process/geometry checks, not complete natural matches or PS1 hardware evidence.

Remaining work includes full native defensive/action classification, other
offensive and recovery leaves, original winner-transfer routines, missing
UMK3 command/combo data, effects, program fit and rendering/input latency.
The supplied disc is MK3; source/common-heap evidence must not be described as
full retail UMK3 parity. Deployment still requires one fitting padded `.uze`
containing its concatenated payload through packrom `dependency=`.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_reacting.py -v
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_wait.py -v
```
