# Iteration 182: read-only platform probes in standalone AVR assembly

Local v1 development build 53, not published. Public build remains 50.

JoustPreview_Probe is now standalone AVR in tools/native_prediction_probe_avr.S,
derived from the confirmed native platform detector. It preserves the original
point offsets, descending platform/mask order, signed-byte slope distances,
overlap comparisons, collision tie-breaking, landing adjustment and lava bridge
width arithmetic. All seven result bytes, including uncertainty, are stored in
the caller's temporary collision structure. Shared game RAM is only read.
Ambiguous scratch-dependent results still suppress prediction; this pass does
not add prediction for combat or any other world outcome.

Only the Y output pointer is saved (two register bytes). Other working registers
are caller-saved; no private SRAM or software carry state is used. Collision
layout offsets are shared with C and checked with offsetof assertions. The
retained C implementation stays available for host and real-AVR comparisons.
The support predicate, shallow-bridge wrapper and response logic remain in C.

Program size: 59,940 bytes, saving 202 bytes versus build 52 and leaving 1,500
application flash bytes. Fixed SRAM stays 2,288 bytes: 49 RAM tiles and 240
stack bytes. No RAM tiles are added. The kernel and shared firmware are
unchanged, as is the appended arcade audio pack. The ROM still contains the
standard SPI RAM and fast SD hints.

The expanded probe fixture compares the return byte, every collision field,
all 19 input motion bytes and all 1,213 shared RAM bytes, with buffer-boundary,
r1 and software-carry guards. It covers the full 256x256 coordinate grid with
all eleven valid point indices distributed across it, absent/present/single
platform masks and bridge widths, plus targeted platform-edge coordinates.
Point selection is computed and fenced before either timed call. An initial
fixture incorrectly charged modulo selection to assembly only; its timing was
discarded and the corrected complete suite was rerun. Timing results are
isolated -Os fixture measurements, not whole-game speedup claims.

Report: default/native/iteration182-verification.json.
Matching ROM/ELF/HEX, budget/config/provenance: default/native/iteration182-build53/.
Probe reference results: default/native/prediction53/prediction-assembly-verification.json.
Hardware testing is not claimed.

All 81,920 new probe comparisons pass with zero mismatches: the 65,536-position
grid and 16,384 targeted edge cases. Isolated cycle reductions are 39.5% for
the grid and 32.5% for edge cases. Sanitized host checks pass 65,523 exact
movement cases, 11 conservative fallbacks, 256 queue cases and 260 delayed
UART grants. All 13 video scenes have zero pixel mismatches, sync failures or
compositor overruns at 60 Hz video / 30 Hz composition. Peak measured stack
is 185 bytes with 55 untouched. The actual-ROM paired test passes 105 matching
completed states, late join, solo wave-1 restart, both-seat re-entry/quit,
mixed sample/synth audio and 48-byte stack guards. All 216 applied prediction
checkpoints preserve shared RAM/carry. UART errors: zero. Maximum line cycle
deviation: two. Current source provenance matches the tested ROM.
