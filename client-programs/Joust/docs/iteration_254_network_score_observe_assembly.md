# Local build 124: local score observation in assembly

`tools/native_net_score_observe_avr.S` implements `JoustScores_Observe`, replacing
its production C body. The original body remains only as noncompiled reference
text in `docs/reference/network_score_observe.c.txt`.

Demo, frontend mode, unavailable-service and score-only gates retain their
original order and behavior. Each live seat clears its exhausted-life bit; an
exhausted seat is considered only once. A new score replaces pending data only
when no score is pending or its value is strictly greater. Equal scores retain
the original opcode and bytes. Both seats share the pending maximum, and both
exhaustion bits are marked even when the second score does not replace it.

The loop uses PlayerCount's low bit to select seats, while the request's board
flag uses the original raw nonzero PlayerCount test. Difficulty retains only its
low two bits. The pending opcode/value still borrow cursor, status and reason.
The converter's proven all-nibble maximum of 16,666,650 permits a 24-bit pending
comparison. Seat and exhaustion bit use saved registers across ScoreValue;
other scratch state uses caller-saved registers. ScoreValue's pure/read-only
contract is retained. New compile-time checks cover pending/submission bits and
JPAUSE, alongside the existing score-state layout checks.

The AVR fixture passes 270,336 independent C comparisons. Its 8,192 primary
cases compare full game RAM, guarded network state, frontend mode and r1. They
include zero, all-15 nibbles, varied score bytes and both seats. A read-only
ScoreValue wrapper deliberately clobbers all available caller registers while
preserving the u32 result. Four 65,536-case batches sweep every demo/flag pair,
frontend/flag pair and player-count/lives pair, plus the cross product of flags,
comparison thresholds, both life states, player count and four difficulties.
Thresholds include values immediately below, equal to and above each fixed
score, zero and the largest pending value. Sweeps verify control/score bytes on
every case and retain game RAM canaries. Every case compares all network bytes,
including guards. Batches retain the emulator's existing cycle cap.

Worst fixture cost falls from 687 to 623 cycles; total cost falls from
40,358,698 to 27,366,790 cycles. These include score conversion and, in the
primary batch, deliberate register clobbers. The linked observer shrinks from
238 C bytes to 186 assembly bytes. Whole-program code falls from 61,262 to
61,194 bytes, leaving 246 before the audio boundary. The pump is 1,478 bytes.
Fixed SRAM stays 2,128 bytes, with 56 RAM tiles and a 176-byte stack reserve.
The packaged sample audio and four SD score sectors match build 123 exactly.
Compatibility ID is 124; display remains v1 development.

All 88 linked bytes of ScoreValue match verified build 123. Its archived
2,401,408-case report, including every valid six-digit score for both players,
is retained as baseline evidence; the unchanged exhaustive fixture was not
repeated. The new observer fixture calls the actual converter throughout.

CUEX remote HEAD remains `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Tests use the
clean isolated OpenSSL, Timer1 and GPIO build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`, with executable SHA
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
Every ROM test explicitly uses a 16-byte guard with all 176 stack bytes reserved.
The shared emulator executable was not rebuilt.

All 9,220 video fields pass, including independent source-pixel verification of
all 56 RAM tile slots for both audio backends. Worst preparation is 79,076 cycles
and composition 100,954. Attract, SD sample loading, synthesized fallback and
offline build pass. Peak stack remains 150 bytes, leaving 26 untouched.

Paired play matches 138 shared states over 178 steps per console, including late
join, both-seat re-entry, mapped names, prediction RAM/carry isolation and
BACK/QUIT. UART errors are zero; maximum scanline deviation is two cycles.

Authenticated score uploads remain unverified: current CUEX uses the weak
ue_scores hook returning zero and its adapter has no override. The build-123
attempt and diagnosis are retained without repeating that unsupported test.
No emulator or shared firmware source was changed. Future adapter work must use
the user's current CUEX fork and review the older private fixture before porting.

Final results are in `default/native/iteration254-verification.json`. The
archive `default/native/iteration254-build124/` retains ROM/ELF/HEX/map, source
snapshots, logs and comparison reports, with hashes for every archived file.

The production target remains standalone assembly with no compiled C. Pump
transport/dispatch, score service scheduling and lifecycle, startup/SD/audio
loading, private kernel utilities and asset/state declarations still need
conversion. Nothing was published; public build remains 106. Physical hardware
was not tested.
