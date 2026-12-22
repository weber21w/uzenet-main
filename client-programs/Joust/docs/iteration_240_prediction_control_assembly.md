# Local build 110: prediction construction and control in assembly

`tools/native_prediction_control_avr.S` now implements `JoustPreview_Build`
and `JoustPreview_Step`, including the remaining platform-response control
flow. The motion/collision leaves were already assembly. Native
`joust_prediction.c` now contains ABI assertions only; its C implementation
is retained for host/reference tests.

Construction preserves every eligibility check, reads the local raw controller,
loads temporary motion, applies at most the protocol's two samples, and publishes
only successful poses. A failed second step retains the first successful pose.
An uncertain collision suppresses that candidate. The `joust_preview_applied`
marker remains after each complete pose publication for runtime isolation tests.
Neither constructor nor motion control writes confirmed gameplay RAM, software
carry, scores or audio. Temporary motion and collision data remain on the stack.

Animation/foot frame selection uses bounded nibble reductions modulo three
and five; there is no variable-length subtraction loop or work deferred to
later frames. The frame selector is tested across all byte values in the
construction cases. The assembly step retains the original supported-ground
bounce, skid cleanup, landing/skip rules, shallow probes, asymmetric ceiling
response and trailing fire-state normalization.

`tools/native_net_preview_avr.S` also implements `JoustNet_Preview`, preserving
its existing input packing, pending-menu rejection, prefix disable behavior,
one/two-sample result and age-budget update order. This helper is allowed to
age private network status; confirmed game RAM is unaffected. New offset
assertions bind its status/queue accesses to the actual C network structure.

The conversion adds 178 linked flash bytes compared with build 109: application
size is 61,338 bytes, leaving 102 free. Splitting formerly inlined code into
standalone entry points and using bounded frame arithmetic costs flash. This
iteration prioritizes worst-case execution and assembly ownership rather than
flash savings. It adds no permanent SRAM and retains 56 RAM tiles, 2,128 fixed
SRAM bytes and a 176-byte stack reserve. Appended audio and score sectors are
unchanged.

AVR verification covers 98,304 comparisons:

- 8,192 offline constructor cases and 8,192 network constructor cases, with
  every eligibility rejection, both seats, zero/one/two samples, partial success,
  frame arithmetic, guarded pose/motion, callback arguments and register clobbers.
- 8,192 step-control cases with adversarial motion/collision callbacks.
- 8,192 further step cases linked to the actual assembly motion/collision leaves.
- Every one of the 65,536 packed queue words, with representative raw pads,
  status ages and playing states. All network bytes and guarded outputs match C.

Constructor worst-case reference cost falls from 1,616 to 1,479 cycles;
step control from 1,428 to 1,388; stepping with real leaves from 1,491 to 1,448;
queue handling from 223 to 115. These are isolated test workloads, not a claim
that every full game frame saves the sum of those maxima. The retained host
motion/guard suites also pass with ASan and UBSan: 65,523 exact motion cases,
11 conservative fallbacks and unchanged full RAM/carry.

The final video suite passes 9,220 fields with no source-pixel, sync, cadence,
image-hold or compositor-overrun failures. Both audio backends fill and verify
all 56 RAM-tile slots. Worst preparation is 79,391 cycles; composition is
101,050. Peak stack remains 150 bytes, leaving 26 untouched. SD/sample startup,
synth fallback, attract/high-score transitions and an offline ROM build pass.

Paired actual ROMs match 138 completed states at 178 steps per peer. Live
previews move both local seats while RAM/carry isolation holds at every
publication marker. Late join preserves host progress; both-seat re-entry,
BACK/QUIT and names pass. Both peers retain the 26-byte stack margin and report
zero UART errors, with at most two cycles of scanline deviation.

Evidence is in `default/native/iteration240-verification.json` and
`default/native/iteration240-build110`. Shared kernel and firmware are unchanged.
This is local build 110; published build remains 106. Physical hardware is
not tested in this iteration.
