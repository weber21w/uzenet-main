# Iteration 178: bounded local display prediction

Local v1 development build 49, not published. Public build remains 46.

This follows KittyBros' local display approach while retaining Joust's confirmed
lockstep simulation. No remote inputs, combat, enemies, eggs, scores, lives,
sounds, world timers or checksums are predicted. No full-world rollback or
SPI RAM is required. The renderer projects only its assigned normal mounted
player and keeps that player's rider anchored to the same projected pose.

Each composition starts from confirmed motion and replays at most two 30 Hz
movement steps, about 67 ms. Existing submitted samples are replayed oldest
first. A current unsent input is included only when the two-step budget has
room; full queues are preserved and not replaced with newer controls. This
hides the ordinary local input delay but does not eliminate stalls or make
confirmed jousts immediate. Corrections rebase directly; correction smoothing
is not included in this pass. Temporary visual overlap in combat is possible.

Movement mirrors flap edge/debounce and both NMI fire samples, ground input
delay, air steering, skids, ground animation, gravity/velocity limits, wrapping,
ceiling rebound and the original platform/bridge point probes. All arithmetic
runs on a temporary motion structure. Ambiguous scratch-dependent collision
results or a predicted troll/death-height crossing stop the preview at the
last safe projected pose; confirmed game state is never patched and restored.

Three submitted samples fit in 12 bits: left/right/fire/menu four-bit nibbles.
The remaining four bits encode FIFO count and the two neutral startup grants.
START/SELECT suppress prediction. Only a successfully queued new EXCHANGE
appends; TX retries, compact status, CHECK and score requests do not. A consumed
confirmed step retires exactly one sample after the neutral prefix. Unexpected
confirmation or queue overflow disables preview until a timeline reset while
leaving authoritative play intact. Join commit resets the FIFO for the new
two-neutral prefix. The fixed delay and prefix share one compile-time constant.

A saturating four-bit age uses the unused high bits of net.status; all public
status reads mask them. A confirmed step clears age. Four compositions without
progress reach eight video fields (about 133 ms) and suppress preview. Pause,
lobby/snapshot transfer, game ending, demo, death, respawn, invulnerability,
unmounted birds and invalid history also suppress it. There is no mid-match
network policy change and no firmware/protocol implementation update.

The queue adds exactly two persistent SRAM bytes: fixed SRAM is 2,288 bytes,
49 RAM tiles remain and stack reserve is exactly 240 bytes. Disposable motion
lives in a deliberately non-inlined JoustPreview_Build call, released before
the sprite visitor descends. An early multiplayer guard failure exposed LTO
extending its lifetime; the final build passes all 48-byte guards. Maximum
video-scene stack usage is recorded in the verification report. Program size
is 60,178 bytes, leaving 1,262 application bytes. The appended arcade pack is
unchanged; the same ROM retains sample and synthesized audio backends.

Validation with address/undefined sanitizers: 65,523 exact one/two-step motion
comparisons against existing confirmed C primitives, 11 conservative fallbacks,
256 raw-input FIFO cases, 260 actual UART delayed grants across both seats,
neutral prefix, retry/status/hash isolation, age saturation, join reset and
mismatch fallback. Full game RAM/carry stays unchanged during every preview.
Guard tests cover both assigned seats and all suppressed states.

The paired actual-ROM test enables normal birds at the same confirmed boundary
on both peers, then uses AVR entry/applied markers to inspect real prediction.
It observed 94/122 previewed movement steps on host/guest, 86/115 with visible
position changes, and proved shared RAM/carry unchanged at all 216 checkpoints.
Only the local seat was projected. All 105 matching completed game states,
late join, solo wave-1 restart, both-seat re-entry/quit, mixed sample/synth audio,
48-byte stack guards and UART/video timing checks pass. All 13 video scenes
have zero source-pixel mismatches, sync errors or compositor overruns. Default
public-browser sample loading and menu checks pass. All 47 kernel source
hashes match. Hardware/listening/network-feel testing is not claimed.

The machine ran out of C: space during development. Only regenerable Joust
object files were removed; generated artifacts were losslessly compressed.
The final paired artifacts were written under /tmp to avoid filesystem failures;
the result and selected screenshots are copied into default/native/prediction49/.
No source, ROM archive, verification report or shared firmware was removed.

Report: default/native/iteration178-verification.json. Matching ROM/ELF/HEX,
budget/config/provenance: default/native/iteration178-build49/. Tests:
tools/check_joust_prediction.py --sanitize; tools/check_joust_room.py with
--prediction-test; tools/check_native_video.py; tools/check_joust_menu.py;
tools/check_web_sample_audio.cjs.
