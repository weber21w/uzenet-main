# Local build 129: score-session lifecycle in assembly

`tools/native_score_lifecycle_avr.S` implements JoustScores_LocalBegin, Close and
Board. The retained behavioral C is `docs/reference/network_score_lifecycle.c.txt`;
the finalizer checks those notes against the immutable build-128 source.

LocalBegin is linked into the production game. It returns while Playing, ROOM
or WAITING, starts a score-only session when necessary, and otherwise clears
only the two submitted-seat bits. The phase subtraction/range test preserves
all raw phase bytes. Masking the submitted bits in a scratch register before
testing SC_ONLY leaves that bit intact; a single final store serves both paths.
Start's callback happens before flags are replaced with SC_ONLY.

Close and Board were already excluded from the linked ROM by
`JOUST_ONLINE_LEADERBOARD_UI=0`. Their source implementations are now assembly,
and tested directly, but this build does not enable the online leaderboard UI
or claim that these two C implementations previously shipped. They remain
separate function sections and are discarded from the production ELF.

Close checks SC_ONLY and clears flags after Stop. Board preserves all eight
board bits across Playing, Start and three independent workspace borrows. The
first borrow clears exactly 112 bytes. A second borrow stores PENDING at offset
110; a third stores the board at 111. Query flags are loaded after that final
callback, preserving changes to unrelated bits. Board keeps one callee-saved
register and restores it on every path. No workspace pointer is reused across
borrows. The multiply-free zeroing loop leaves r1 unchanged.

The independent AVR fixture passes 270,336 comparisons: 8,192 primary cases,
all 65,536 phase/flag pairs for each of the three functions, and all 65,536
board/flag pairs. Primary cases compare full game RAM, guarded network/workspace
state, phases and callback traces. Callbacks change pointers, metadata, flags,
phase and game state while clobbering caller registers. Sweeps preserve a full
game canary. The actual assembly Playing query is used by both versions; its
previous independent exhaustive C comparison remains baseline evidence.

Both versions use the same assembly invocation wrapper. Total fixture cost falls
from 225,574,857 to 225,474,760 cycles. The suite's maximum remains 2,795 cycles,
including expensive mutation callbacks. LocalBegin's phase/flag maximum improves
from 299 to 298; Close and Board maxima are unchanged. Every batch has a
non-increasing maximum. These are fixture costs, not whole-frame measurements.

Linked LocalBegin shrinks from 44 to 42 bytes. The program falls from 61,208 to
61,206 bytes, leaving 234 before the audio boundary. Close and Board use 16 and
92 bytes in the unrelaxed comparison fixture; neither ships in this UI profile.
The pump stays 1,278 bytes, Complete 250, and the workspace aliases still share
the unchanged 46-byte borrower. Fixed SRAM is 2,128 bytes, with 56 RAM tiles and
a 176-byte stack reserve. Appended audio and four SD score sectors match build
128 exactly. Compatibility ID is 129; display remains v1 development.

CUEX remote HEAD remains `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Tests use the
clean isolated OpenSSL, Timer1 and GPIO build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`, binary SHA
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
No shared executable, firmware or kernel was modified. Runtime ROM tests enforce
an explicit 16-byte guard with the entire 176-byte reserve intact.

All 9,220 video fields pass, including independent source-pixel checks of all
56 slots in both audio backends. Worst preparation remains 79,075 cycles and
composition 100,951. Attract, SPI loading, synthesized fallback, 19 synth effects
and offline build pass. Peak stack remains 150 bytes, leaving 26 untouched.
Physical hardware was not tested.

Paired play matches 138 shared states through 178 steps per seat. Late join
preserves host progress; both-seat reentry, prediction, mapped names and BACK/QUIT
pass. UART checks report zero errors and maximum line deviation of two.

The build-128 live development identity and saved automatic TLS profile remain
available outside the repository. Their sanitized two-boot evidence is retained
as build-128 baseline evidence; this iteration does not re-test the live profile.
Score submission remains unverified because CUEX still lacks the score-service
adapter override. No production score or room was created. Public build remains
106; nothing was published.

Final results are `default/native/iteration259-verification.json`; the archive
`default/native/iteration259-build129/` contains ROM/ELF/HEX/map, source snapshots,
comparison results, logs, timing/pixel checks and hashes covering every file.
Credentials are excluded. Production C remains in Start/Stop, pump dispatch and
transport, ROW replies, score scheduling, private startup/SD/audio/kernel
utilities, and asset/state declarations. Continue converting bounded pieces
without changing multiplayer semantics, cadence, RAM tiles or the stack reserve.
