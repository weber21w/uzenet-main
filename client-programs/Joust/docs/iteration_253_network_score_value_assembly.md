# Local build 123: network score conversion in assembly

`tools/native_net_score_value_avr.S` implements `JoustNet_ScoreValue`, replacing
the production C `score_value` used by local score observation and lockstep
score submission. The original implementation remains only as noncompiled
reference text in `docs/reference/network_score_value.c.txt`.

The routine reads three packed score bytes, processes all six nibbles in their
original order and appends the displayed decimal zero. It preserves the C
behavior for non-BCD nibbles too: six digits of 15 yield 16,666,650, which fits
in 24 bits. A three-byte accumulator therefore suffices for every possible
input. The returned u32 has a zero high byte. A shared shift/add helper performs
multiplication by ten; the converter uses no general 32-bit multiply routines.
The player-byte stride comes from generated private RAM offsets, with full
16-bit seat-offset arithmetic. Only caller-saved registers are used, r1 is
restored after the seat multiply, and score/game storage remains read-only.

`tools/check_net_score_value_assembly.py` passes 2,401,408 comparisons against
the independent archived C behavior. The 8,192 primary cases compare full game
RAM with guards and include random inputs, zero, valid maximum, all-15 nibbles
and carry boundaries. Six 65,536-case sweeps exercise every byte pair in each
position with the remaining byte fixed to zero or 255. Twenty additional
100,000-case batches check all one million valid six-digit scores for both
players against C and a separate decimal oracle. Sweeps check score bytes on
every call and leave the rest of game RAM as a canary. Tests verify the full
u32 return and r1 zero. Batches stay within the emulator's existing cycle cap;
the initial larger valid-score batches were split after hitting that cap.

Worst fixture cost falls from 440 to 219 cycles; total measured conversion
cost falls from 1,056,218,112 to 524,712,320 cycles. The linked converter shrinks
from 102 C bytes to 88 assembly bytes and removes both remaining 32-bit multiply
library helpers (`__muluhisi3` and `__umulhisi3`). Whole-program code falls from
61,320 to 61,262 bytes, leaving 178 bytes before the audio boundary. The C pump
is 1,478 bytes and score observation remains C. Fixed SRAM stays 2,128 bytes,
with 56 RAM tiles and a 176-byte stack reserve. The sample audio and four SD
score sectors match build 122 exactly. Compatibility ID is 123; display remains
v1 development.

CUEX remote HEAD remains `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Final tests
use the clean isolated OpenSSL, Timer1 and GPIO build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`, with executable SHA
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared emulator executable was not rebuilt. All ROM tests explicitly use
a 16-byte guard while retaining the 176-byte stack reserve.

All 9,220 video fields pass, including independent source-pixel verification of
all 56 RAM tile slots for both audio backends. Worst preparation is 79,220 cycles
and composition 100,952. Attract, SD sample loading, synthesized fallback and
offline build pass. Peak stack is 150 bytes, leaving 26 untouched. The early-reply
regression passes 204,800 comparisons.

Final normal paired play matches 138 shared states over 178 steps per console,
including late join, both-seat re-entry, mapped names, prediction RAM/carry
isolation and BACK/QUIT. UART errors are zero; maximum scanline deviation is
two cycles.

The optional authenticated-score attempt completed gameplay assertions but
failed the final database check with no submissions. The current CUEX adapter
has no `ue_scores` override: its portable endpoint uses a weak default hook
returning zero, which turns the score opcode into UE_BAD_REQUEST. No score RPC
reaches the sidecar. Authenticated score submission is therefore unverified on
this unmodified emulator. The failed attempt, source evidence and diagnosis are
retained; the final paired test runs without that unsupported assertion. The
current CUEX source and binary remain unchanged. Future score-adapter work must
start from the user's current fork, with the old adapter fixture reviewed before
porting. Final paired-gameplay results and the limitation are recorded in
`default/native/iteration253-verification.json`. The archive
`default/native/iteration253-build123/` retains ROM/ELF/HEX/map, source snapshots,
logs and comparison reports, with a hash manifest covering every archived file.

The production target remains standalone assembly with no compiled C. Pump
transport/dispatch, score observation and service handling, lifecycle code,
startup/SD/audio loading, private kernel utilities and asset/state declarations
still need conversion. Shared firmware, shared kernel and production services
were not changed. Nothing was published; public build remains 106. Physical
hardware was not tested.
