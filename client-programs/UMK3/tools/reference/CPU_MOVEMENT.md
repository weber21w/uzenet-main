# Resumable native CPU locomotion

`cpu_move.c` expresses the MKDRONE `d_stalk_a11` and `d_run_a11` helpers as
continuation events, suitable for the existing field-driven AVR engine. State
is six bytes; no private C stack is retained across fields.

The engine starts a positive-duration helper, performs its setup events, then
acknowledges each event to obtain the next. `SLEEP` yields exactly one logic
field. All other events continue within the same field. A binding must perform
real facing, turbo reduction, winner checks, animation-rate advancement,
`d_beware`, live native-distance sampling and stop-me behavior in that order.
If winner/beware transfers the process, discard the movement continuation.
A facing failure transfers to the native turnaround process.

Arrival uses strict `distance < threshold`, after the first full sleep and after
the interruptible callbacks. The duration decrements only when outside range.
Consequently an arrival on the final allowed field retains `remaining=1`;
expiry leaves zero. Both successful arrival and expiry execute stop-me and
return `SYSTEM_ZERO_SET`. Distances/thresholds use native integer roots, not
rounded half-resolution screen coordinates; native callers use positive short
thresholds (51 or59 for the routines audited here).

## Evidence

`source_cpu_movement.verify` checks supplied SCUS_94201 instruction words:
walk-for-combos at0x80054968 passes48 fields and threshold59, calls the stalk
helper, compares its return to2 and exits through the reaction path. The stalk
helper's strict-distance test and timer decrement are checked at0x80054a8c
onward. `dist_retp` calls stop-me and returns2 at0x80054cf4 onward. The run-close
call at0x80054f40 passes64 fields and threshold51 to the run helper.

This resolves the previous source ambiguity for the supplied MK3 disc:
walk-for-combos exits after stalking rather than selecting `dtbl_w4c`. No claim
is made that an unavailable UMK3 retail executable has identical instructions.

Host tests execute the extracted native C helper bodies with scripted callbacks
and compare complete event counts/hashes, sleeps, return values and remaining
durations against the continuation controller. The tested source helpers retain
their control flow; the run helper's final local timer is additionally recorded.
Scripts cover facing loss, winner and beware transfers, exact threshold edges,
arrival/expiry, and native durations1,2,3,48,64 and6400. The host suite passes with
undefined-behavior checking. Separate linked AVR tests compare12,705 transitions
and ABI cases with portable C.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_movement.py -v
python3 tools/check_cpu_move_avr.py
```

The initial GCC15.1.0 module is196 standalone flash bytes, with six state bytes.
It is not integrated into the production game. Event handlers, arrival attack
selection, native classifiers, RNG ownership and game-wide process ordering
still require binding and current-ROM regression tests.

## Integration constraints

Published Build5's measured swipe path reaches SP4110. Static storage ends at
4071, with a required16-byte reserve through4086, leaving24 additional bytes on
that tested path. Adding the selector's84-byte SRAM table copy is unsuitable.
The existing adapted CPU consumes65 resident table bytes (odds9, plans48,
buttons8); replacing those tables with direct reads from the embedded payload
can recover that space. Use existing scratch where lifetimes permit and verify
actual stack depth after the binding. Standalone module sizes are not
incremental production-link costs.
