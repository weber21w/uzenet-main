# FujiNet Texas Holdem for Uzebox

Mode 5 (40 x 28 tiles) poker with two hole cards, five community cards,
server-offered betting actions, chip balances, pot, turn timer and showdown
results. Four players fit on a page; Y switches pages for up to eight players.
No sprites or SPI RAM are required. Chips have no monetary value.

## Build

From `default/`, with AVR GCC, make, Python 3 and packrom:

```sh
make UZEBOX_ROOT=/mnt/c/uzebox-master
```

Output: `default/FN_HOLDM.UZE`. `official-rom.json` supplies build 1 and the
`FNHOLDEM` identity. `PYTHON` and `PACKROM` can override executable paths.
The adjacent UzenetRadio bootstrap and silent mixer service UART during video
interrupts. Generated graphics are included; `make_tiles.py` regenerates them.

## Controls

- Left/Right: choose a table, or select a betting action at the table.
- Up/Down: choose a local identity slot before joining.
- A: join or confirm the selected action.
- Y: switch player pages.
- Select: leave the table.
- Start: retry connection or refresh after an error.

Check/call is initially selected when offered; every action requires A.
The server handles blinds, raises, all-in bets, side pots, concealed cards,
showdown and the next hand. Refresh after a timeout before another action;
uncertain moves are not automatically resent.

## Server and validation

See [local setup and protocol](../../fujinet/integration/HOLDEM.md).
Local tests cover full hands, all-in runout, hidden/revealed cards, next hand,
leave/rejoin and eight-player chunking. The compiled ROM is tested in CUzeboxEX
through a local UART bridge to the actual game server. Browser command-filter
checks pass. Live browser bootstrap, join and leave are verified. Physical hardware and mixed play
with original FujiNet clients remain unverified. Published on uzenet.us on October 24, 2026.

The server comes from the pinned FujiNetWIFI/servers revision in
`fujinet/sources.json`. The AVR client uses original card tiles and the Uzebox
kernel font, reusing the Uzebox Stud client's presentation and transport.

Public release validation and limits: [release report](../../fujinet/PUBLISHED-20261024.md).
