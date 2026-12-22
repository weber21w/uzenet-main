# Iteration 183: prediction support and response helpers in AVR assembly

Local v1 development build 54, not published. Public build remains 50.

JoustPreview_Supported, JoustPreview_Shallow and JoustPreview_Bounce now use
standalone AVR in tools/native_prediction_probe_avr.S. Support uses the normal
or skidding point, scans platforms in the original order, preserves inclusive
platform inset bounds and strict bridge bounds, and returns a local boolean.
The shallow exception preserves its exact coordinate/leftward tests and writes
only uncertainty/X/Y. Otherwise it tail-calls the existing pure point probe.
Bounce preserves landing-bit priority, left-hit priority over vertical flags,
the asymmetric correction rules, byte negation and unsigned shift behavior.

Support and bounce are leaf routines with caller-saved registers only. The
shallow wrapper has no private frame and reuses the existing probe's Y save on
fallback. None allocates persistent SRAM, changes software carry, writes shared
game scratch, or changes authoritative gameplay. All result data remains in
caller-owned temporary motion/collision structures. Retained C remains available
for host and real-AVR comparisons. The platform coordination routine remains C.

Program size: 59,918 bytes, saving 22 bytes versus build 53 and leaving 1,522
application flash bytes free. Fixed SRAM remains 2,288 bytes: 49 RAM tiles and
240 stack bytes. No RAM tiles are added. All 47 kernel sources match the
baseline, and shared firmware and the appended sound pack are unchanged.

New reference cases target all seven platform edges and lava bridge support,
normal/skidding points, absent/single/full masks, inset and strict boundaries,
coordinates around the shallow exception, both velocity signs and both seats.
Bounce cases cover all 256 hit flag bytes, zero/sign/byte velocity boundaries
and randomized correction coordinates. Every return/result byte, all 19 motion
bytes, all seven collision bytes, all 1,213 shared RAM bytes, boundary canaries,
r1 and software carry are compared against retained C. Input selection stays
outside both timing windows. Shallow path cycle totals include the existing
point-probe fallback; timings are isolated -Os fixtures, not whole-game gains.

Report: default/native/iteration183-verification.json.
Matching ROM/ELF/HEX, budget/config/provenance: default/native/iteration183-build54/.
Reference results: default/native/prediction54/prediction-assembly-verification.json.
Hardware testing is not claimed.

All 49,152 new AVR comparisons pass, 16,384 per helper. Isolated cycle
reductions: support 39.8%, shallow paths 39.2% (including existing probe
fallback), and bounce 4.5%. Sanitized host tests pass 65,523 movement cases,
11 conservative fallbacks, 256 queue cases and 260 delayed UART grants.
All 13 video scenes pass with zero source-pixel, sync or compositor errors
at 60 Hz video / 30 Hz composition. Peak stack is 185 bytes with 55 untouched.

The paired actual ROMs pass 105 matching completed game states, late join,
solo wave-1 restart, both-seat re-entry/quit, mixed sample/synth audio and
48-byte stack guards. All 216 applied prediction checkpoints preserve shared
RAM/carry. UART errors: zero. Maximum line cycle deviation: two. Current
source provenance matches the tested ROM. All artifacts are archived.
