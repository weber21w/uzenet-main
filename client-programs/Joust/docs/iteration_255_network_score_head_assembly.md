# Local build 125: score opening and initial replies in assembly

`tools/native_net_score_head_avr.S` implements `JoustNet_ScoreOpen` and
`JoustNet_ScoreReplyHead`. The old C opening helper and initial score-reply
branches are retained only in `docs/reference/network_score_head.c.txt`.
The C pump keeps its score-phase gate, FETCH/ROW handling and default continuation.

ScoreOpen writes the opcode before copying configuration bytes directly from
program memory into the borrowed request. Offset 6 copies two bytes; other
offsets copy three. The untouched request tail stays untouched. The helper
then tail-calls Request with phase SCORE_OPEN, opcode SCORES and the correct
payload length. Request rejection and callback state changes remain visible.

ScoreReplyHead handles multiplayer submission completion before general status
errors, preserving the unavailable flag and confirmed-step completion even for
malformed/error replies. Other status errors call Fail and continue RX. CAPS
validates length/version before opening offset zero. OPEN validates its reply
before advancing the low-three-bit offset; completed staging moves to IDLE.
Score-only SEND also moves to IDLE without inspecting unused payload bytes.
Unhandled successful replies return false for the remaining FETCH/ROW code.
Callbacks may mutate all state and clobber all caller registers; the helper
still returns the explicit handled result. Both routines use only caller-saved
registers and create no local stack frame. New ABI checks cover the score phases,
service opcode, version, pending response and OPEN opcode bit.

The AVR fixture passes 336,896 comparisons against the archived C behavior.
Its 9,216 primary cases compare full game RAM, guarded network/reply storage,
ordered callback snapshots, return values and r1. They include normal and aliased
reply buffers, null-pointer short circuits, callback mutations and rejected
requests. Direct opening cases cover all 256 offset bytes with a padded flash
fixture, including page crossings and offset 6's short copy. Production reaches
offsets 0..7; the padding keeps the broader fixture inputs defined.
Five 65,536-case batches sweep all phase/status pairs, all length/type pairs for
CAPS, OPEN and multiplayer SEND, plus flag/request-byte combinations. Sweep game
RAM remains a canary. Batches retain the emulator's existing cycle cap.

Worst fixture cost improves from 1,401 to 1,375 cycles, including deliberately
expensive callback mutations. Total cost falls from 161,380,260 to 161,036,404
cycles. Some individual paths are slower: the phase/status and CAPS sweeps have
slightly higher totals. Batch maxima never exceed C, with the OPEN sweep equal.
The adjacent score observer passes another 270,336 comparisons.

ScoreOpen is 46 bytes versus 54 C bytes; ScoreReplyHead is 118 bytes. The C pump
shrinks from 1,478 to 1,380 bytes. The last `memcpy_P` dependency disappears,
removing its 18 linked bytes. Whole-program code falls from 61,194 to 61,188 bytes,
leaving 252 before the audio boundary. Fixed SRAM remains 2,128 bytes, with
56 RAM tiles and a 176-byte stack reserve. Packaged audio and all four SD score
sectors match build 124 exactly. Compatibility ID is 125; display stays v1
development. All 88 ScoreValue bytes match the verified baseline; its archived
2,401,408-case report remains evidence without repeating the unchanged fixture.

CUEX remote HEAD remains `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Tests use the
clean isolated OpenSSL, Timer1 and GPIO build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`, with executable SHA
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
All ROM tests explicitly enforce a 16-byte guard with all 176 stack bytes
reserved. The shared emulator executable was not rebuilt.

All 9,220 video fields pass, including independent source-pixel checks of all
56 RAM tile slots for both audio backends. Worst preparation is 79,076 cycles
and composition 100,954. Attract, SD sample loading, synthesized fallback and
offline build pass. Peak stack remains 150 bytes, leaving 26 untouched.

Paired play matches 138 shared states over 178 steps per console, including late
join, both-seat re-entry, mapped names, prediction RAM/carry isolation and
BACK/QUIT. UART errors are zero; maximum scanline deviation is two cycles.

Authenticated score uploads remain unverified: current CUEX uses a weak
ue_scores hook returning zero, without an adapter override. The build-123
attempt and source proof are retained without repeating that unsupported test.
Future adapter development must use the user's current CUEX fork and review the
older private fixture before porting. No shared firmware or kernel was changed.

Final results are in `default/native/iteration255-verification.json`; the archive
`default/native/iteration255-build125/` retains ROM/ELF/HEX/map, source snapshots,
logs and comparison results, with hashes covering every archived file.
Production C remains in pump transport/dispatch, FETCH/ROW replies, score
scheduling/lifecycle, startup/SD/audio loading, private kernel utilities and
asset/state declarations. Nothing was published; public build remains 106.
Physical hardware was not tested.
