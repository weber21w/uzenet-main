# Local build 126: score FETCH replies in assembly

`tools/native_net_score_fetch_avr.S` implements `JoustNet_ScoreFetchReply`.
ScoreReplyHead now tail-dispatches successful-status FETCH replies to it, removing
the FETCH gate and body from the C pump. ROW replies remain C. The original body
is preserved in `docs/reference/network_score_fetch.c.txt`, with RX continuation
encoded as a true return for the new dispatch contract.

The helper preserves every workspace borrow and intervening access. It captures
the request board before the second borrow, compares it with the current board,
and returns to IDLE on mismatch without clearing the query flag. Malformed
replies record the reply's status when length permits, otherwise USCORE_ERROR;
that value is captured before the destination borrow. Query clearing happens
after that callback, so callback changes to unrelated flag bits are preserved.
Successful replies copy all four token bytes after the destination borrow.

The chained metadata assignment has a subtle linked-C behavior: after clearing
the inner destination, the next workspace borrow occurs before its value is
reloaded and copied to the outer destination. The assembly retains that pointer
and reload. This matters when a callback changes metadata or returns a different
workspace. Both the independent C fixture and the archived build-125 Pump show
this sequence. The finalizer checks its original instruction bytes and archives
a disassembly excerpt. Normal production borrowing leaves both fields zero.
Four callee-saved registers preserve length, captured values and pointers across
callbacks; all return paths restore them and return true to continue RX.

The AVR fixture passes 204,800 comparisons: 8,192 primary cases compare full
game RAM, guarded network/reply/workspace storage, phases, callback snapshots,
return values and r1. Callbacks change pointers, metadata, flags, phase, reply
data and game state while clobbering caller registers. Reply aliases avoid
undefined memcpy overlap. Six 32,768-case batches cover every length/type pair,
every metadata word and every request/current-board byte pair. The initial
larger sweep exceeded the existing cycle cap and was split; the cap is unchanged.
Both direct and tail-dispatched calls are tested. Routed reference calls use
the archived build-125 assembly dispatcher before the retained C FETCH body,
so their timing comparison includes the previous dispatch path too.

Worst fixture cost improves from 2,698 to 2,670 cycles, including deliberately
expensive callback work. Total cost falls from 189,555,879 to 187,709,815 cycles.
These are fixture costs, not whole-pump or frame timings. The dispatcher
regression passes another 336,896 cases; its reference wraps the retained
initial-reply C with the old pump's FETCH handoff, and checks the tail-call ABI.

FETCH occupies 154 bytes. ScoreReplyHead grows from 118 to 128 bytes; the C pump
shrinks from 1,380 to 1,278. Whole-program code grows from 61,188 to 61,242 bytes,
leaving 198 before the audio boundary. Fixed SRAM remains 2,128 bytes, with
56 RAM tiles and a 176-byte stack reserve. The packaged audio and four SD score
sectors match build 125 exactly. Compatibility ID is 126; display stays v1
development. ScoreValue's 88 bytes remain identical to the verified baseline,
and its archived exhaustive comparison report is retained without rerunning it.

CUEX remote HEAD remains `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Tests use the
clean isolated OpenSSL, Timer1 and GPIO build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`, with executable SHA
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
All ROM tests explicitly enforce a 16-byte guard with all 176 stack bytes
reserved. The shared emulator executable was not rebuilt.

All 9,220 video fields pass, including independent source-pixel checks of every
RAM tile slot for both audio backends. Worst preparation is 79,076 cycles and
composition 100,954. Attract, SD sample loading, synthesized fallback and offline
build pass. Peak stack remains 150 bytes, leaving 26 untouched.

Paired play matches 138 shared states through 178 steps per seat. Late join
preserves host progress; both-seat reentry, local prediction and BACK/QUIT pass.
UART checks report zero errors and maximum line deviation of two.

End-to-end score service behavior remains unverified: current CUEX uses the weak
ue_scores hook returning zero, without an adapter override. The build-123 attempt
and source proof are retained without repeating that unsupported test. Future
adapter work must use the user's current fork and review the older fixture before
porting. No shared firmware or kernel was changed.

Final results are in `default/native/iteration256-verification.json`. The archive
`default/native/iteration256-build126/` retains ROM/ELF/HEX/map, source snapshots,
logs and comparison results, with hashes covering every archived file.
Production C remains in pump transport/dispatch, ROW replies, score scheduling/
lifecycle, startup/SD/audio loading, private kernel utilities and asset/state
declarations. Nothing was published; public build remains 106. Physical hardware
was not tested.
