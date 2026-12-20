# FujiNet Connect Four for Uzebox

A Mode 5 (40 x 28 tiles) adaptation of FujiNet's eight-column, seven-row
Connect Four. The blue board, red/yellow counters and four-in-a-row gameplay
follow the original Atari/ADAM game. Artwork and implementation are new.
No sprites, SD assets or SPI RAM are required.

## Build

From `default/`, with AVR GCC, make, Python 3, the Uzebox kernel and packrom:

```sh
make UZEBOX_ROOT=/mnt/c/uzebox-master
```

The result is `default/FN_CONN4.UZE`. Override `PYTHON` and `PACKROM` if needed.
`official-rom.json` supplies the build number; the Room ID is `FNCONN41`.
The adjacent UzenetRadio bootstrap and silent mixer service UART during video
interrupts. Generated `tiles.inc` is included; `make_tiles.py` regenerates it.

## Play

- Left/Right: choose one of 16 tables; at a table, choose a column.
- Up/Down: choose a local identity slot before joining.
- A: join, drop a counter on your turn, or request a rematch after a win/draw.
- Select: leave the table.
- Start: retry connection or refresh after an error.

The first player is red and moves first. The second is yellow. A table starts
when both join. Four matching counters horizontally, vertically or diagonally
win; a filled board without a winner draws. Both players must request a
rematch. A disconnected seat expires after 60 seconds without requests.
If an opponent leaves, exit and join a table again.

## Networking and validation

[Server setup and protocol](../../fujinet/integration/CONNECT_FOUR.md).
Unlike the earlier FujiNet ports, this game has no upstream game server:
the originals use direct TCP between players. This adaptation uses UzeNet
Room tables with server-validated turns, full-board snapshots and revision
checks. It does not yet connect to the original TCP/6502 clients.

Tests cover directional wins, draws, full columns, wrong/stale moves,
duplicate requests, rematches, departure/expiry and 200 simulated games.
Two actual CUzeboxEX ROM instances pass a match, rematch and leave/rejoin
through a local UART bridge. Browser command-filter checks pass. Live browser bootstrap, join and leave are verified. Physical hardware and original FujiNet-client interoperability are unverified.
Published on uzenet.us on October 24, 2026; guest bootstrap, table join, state reception and leave are checked in the live web emulator.

Original references are pinned in `fujinet/sources.json`:
[Atari](https://github.com/FujiNetWIFI/fujinet-apps/blob/880eb137f0c5f14cc0726117dcad45ac999630b5/connect-four/atari/connect4-fujinet.txt),
[ADAM](https://github.com/FujiNetWIFI/fujinet-apps/blob/880eb137f0c5f14cc0726117dcad45ac999630b5/connect-four/adam/src/main.c).

Public release validation and limits: [release report](../../fujinet/PUBLISHED-20261024.md).
