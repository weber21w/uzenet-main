# Named online lobby and score border (development build 6)

The online game now waits on a black screen after connecting. It shows the
local player's uppercase name and the exact prompt START - OTHERS / LATE JOIN,
wrapped over two lines for the 20-column display. START begins solo play;
the room remains open to a second console. B cancels. If a second console
joins while waiting, both names appear for a 60-step countdown before play.

The lobby uses the existing confirmed lockstep inputs. Its timer borrows the
unused title debounce byte in game RAM, so the late-join snapshot includes it.
Names reuse the final 16 bytes of the idle sprite command pool. The presenter
does not build gameplay sprites while waiting. Name requests use firmware
uppercase formatting and only query occupied seats. The shared firmware was
not modified.

The score's black strip is limited to columns 4 through 15 of row 21. Original
border tiles at columns 3 and 16 remain intact. P1/P2 occupy columns 4 and 5,
the score occupies 6 through 11, and L plus lives occupies 12 through 15.
Sprite clipping uses the same revised bounds, including shaken platform rows.

## Browser timeout

READY can arrive before the initial ROSTER. Starting services from the room
ticket's capacity mask queued reliable name metadata for the absent second
player and prevented the initial barrier from completing. The browser adapter
now holds readiness until the first roster is known. This change is confined
to uzenet-browser/browser_endpoint.c. The regression test beside it exercises
both arrival orders, duplicate READY, and a solo barrier. A candidate browser
was built from the public source archive and tested with local Playwright
response overrides against the live room service; this does not deploy it.

## Budget and verification

Final AVR build: 61,436 bytes flash, 49 RAM tiles, 244 bytes stack space,
160 by 184 scanout at 60 Hz and 30 Hz game updates. The flash image leaves four bytes in the 60 KiB application region. Linker assertions enforce the limit.
The default compatibility build is 6; the version remains v1 development.

Host gameplay/font tests pass. The first candidate passed all 13 rendering
cases with zero pixel mismatches, sync errors, or compositor overruns. Its
paired test passed a waiting-room join/countdown (105 matched states), and
solo START, paused-host drop-in, BACK/QUIT, and both-seat re-entry (158 matched
states), with sample audio enabled and a 48-byte stack guard. Browser tests
also passed solo START/late join and automatic start after a waiting-room join.
The final candidate avoids requesting an absent seat's name. It passed the
normal/menu rendering cases (600 fields), waiting-room join/countdown (105
matched states), and paused-host drop-in, BACK/QUIT and re-entry (118 matched
states). Both paired tests had sample audio enabled, intact 48-byte stack
guards, zero UART errors and at most two cycles of scanline deviation.
The normal default Makefile build is byte-identical to that tested ROM:
`d298490382fef1d6b87963b2095626500830e23b21c93b1a47b8f89ca63a0789`.

The browser roster-order regression passes with current firmware sources.
Repeating the live browser test for the final name-query change was blocked
by the public site's 30 guest sessions/hour/IP limit. The earlier live test
verified both start paths but displayed a spurious E3 message for the missing
second-seat name, which motivated the final change. Do not report that final
live recheck as passed. Proof is in default/native/lobby6-verification/.

No hardware verification or public deployment has been performed for build 6.
The public build 5 release and its archives are preserved.

## Publication follow-up

The requested final prompt is START - OTHERS on row 12 and LATE JOIN on row 13.
The release ROM is rebuilt with that text and retested for normal/menu rendering.
Publication and download hashes are recorded in default/deploy-v1-build6/.

The guest limit reset before release testing. The exact final release ROM passed
live browser tests for solo START plus late join, and waiting-room join with both
names and automatic start. All four browser sessions remained online without E3.
