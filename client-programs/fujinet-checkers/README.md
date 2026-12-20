# FujiNet Checkers for Uzebox

A completed Uzebox adaptation of the unfinished FujiNet Atari Checkers example
by Thomas Cherryhomes. The reference is pinned in `fujinet/sources.json`.
The Uzebox artwork, client and server rules are new; no original Atari network
protocol is implemented. Two players use UzeNet tables, with no local AI.

Build from `default/` with AVR GCC, Python 3, make, packrom and the Uzebox kernel.
The ROM is `FN_CHECK.UZE`, Room ID `FNCHECK1`. Shared UART bootstrap and silent
mixer code come from the adjacent UzenetRadio directory. No SPI RAM is required.

Choose the same table on both consoles. Left/Right chooses a table, Up/Down
chooses a local seat, and A joins. During play use the pad and A to select a
piece, then select its destination. B cancels selection, Select leaves, and
Start retries a connection or refreshes after a rejected move. Both players
press A after a finished game to rematch. Browser keys: arrows, S for A,
A for B, Enter for Start, Tab for Select.

English draughts rules: red moves first, men move/capture forward, kings move
and capture in both directions. Captures are mandatory and all available
successive jumps must be completed with the same piece. Reaching the king row
ends the turn. A player with no legal move loses. Three repeated positions or
40 moves by each side without a capture or man moving draw. Idle seats expire
after 60 seconds. After an opponent leaves, leave and rejoin a table.

The 16-table server validates turns, moves and revisions. Identical requests
reuse the previous reply. Requests are eight bytes:
`8 sequence seat command table source destination revision` on Room tunnel 8.
Commands: 1 join/poll, 2 move, 3 rematch, 5 leave. Replies use the existing
eight-byte FujiNet chunk header plus a 74-byte state: phase, player, turn,
result, revision, rematch mask, occupied mask, forced-jump square (255 if none),
64 cells, and two remaining-piece counts. Cells are 0 empty, 1 red, 2 black,
3 red king, 4 black king. The web gateway accepts only this fixed identity and
protocol; clients cannot specify a host or open arbitrary network connections.

Run `python3 fujinet/integration/test_checkers.py` for rules and adapter tests.
Physical hardware and original FujiNet client cross-play are unverified.
