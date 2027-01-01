# Native first-primitive dispatch

`cpu_ordinary.c` selects the first primitive entered by MKDRONE's `d_elbow`,
`d_knee` and `d_slam`. It does not implement those primitives' later scans,
recovery, combo choices or reaction exits.

Grounded elbow selection tests `is_he_short()` and redirects to knee when
that result is set. Despite its name, the supplied source and MK3 executable
implement this query using the current actor's native multipart height<87.
It must not be inferred from the opponent's stance. `q_is_he_airborn` aliases
the pure opponent query `is_he_airborn`; that preceding query does not change
the current process/actor. See the retail height-query evidence in
`source_cpu_arrival.verify_retail`.

The binding refreshes the native object image before a fresh decision and
after movement animation advances, before locomotion is stopped. The height
query therefore uses native picture bounds and full root coordinates. Render
cropping and scaled screen height do not determine this classification.

Elbow and knee redirect to native rapid-low punches against an airborne
opponent. Slam redirects to rapid-high punches for airborne/boss opponents.
Bosses are outside the supported roster; the portable reference retains that
predicate while the actual roster binding passes false. These rapid-punch
processes remain explicit unsupported entries in the development prototype.

Host tests execute the extracted original C bodies and compare81 primitive
dispatch/predicate combinations, with unsupported input values checked
separately. The actual game-ROM fixture covers64 synthetic native height86/87
cases with independent opponent stance, all eight fighters/both directions,
plus48 airborne redirects. The prior ROM fails the same height fixture by
entering elbow where source requires knee. Source/ROM evidence is archived in
the ordinary-dispatch checkpoint; this is not a natural-match or full native
normal-process parity claim.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_ordinary.py -v
```
