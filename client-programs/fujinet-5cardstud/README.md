# FujiNet 5 Card Stud for Uzebox

A Mode 5 (40 x 28 tiles, 6 x 8 pixels) client for the original FujiNet
5 Card Stud server. Green felt, red/black cards, concealed opponent cards,
chip balances, bets, pot, turn timer, and showdown results use background
tiles. Four players fit on a page; Y switches pages for up to eight players.
No sprites or SPI RAM are required. Chips have no monetary value.

## Build

From `default/`, with AVR GCC, make, the Uzebox kernel, and packrom:

```sh
make UZEBOX_ROOT=/mnt/c/uzebox-master
```

The output is `default/FN_5CARD.UZE`. `official-rom.json` supplies the build
number for the embedded UZROMID1 release marker. The adjacent `UzenetRadio` directory
provides the UART bootstrap and silent custom mixer, which services UART
during video interrupts. Generated `tiles.inc` is included; Python is only
needed to change the graphics using `make_tiles.py`.

## Controls

* Table selection: Left/Right chooses Basement, Den, or a bot table.
* Up/Down selects one of four local identity slots; A joins.
* At the table, Left/Right selects a server-offered betting action; A confirms.
* Y changes the player page; Select leaves; Start refreshes after an error.

Posting/checking/calling is preferred when the available choices change,
but no move is sent without A. The server deals, enforces betting rules,
hides unrevealed cards, pays winners, and starts the next hand automatically.
Refresh after a timeout before choosing another action; uncertain moves are
not automatically retried. The game ID is `FN5STUD1`.

## Server and validation

See [the adapter protocol and local setup](../../fujinet/integration/STUD.md).
The build passes a two-human full-hand protocol test, next-hand and rejoin
checks, and an actual-ROM CUzeboxEX test for joining, cards, betting and leaving.
That ROM test substitutes a local UART bridge for Room authentication.
Build 1 is published on uzenet.us. The public browser test passed library
loading, guest authentication, AVR bootstrap, table join, a betting move and
leave through the authenticated Room connection. In the resident bootloader,
press B (keyboard A) to launch the ROM; press Start (Enter) if the game asks
to retry after connecting online. Physical hardware and mixed play with an
original Atari client remain unverified.

The original [FujiNet client](https://github.com/FujiNetWIFI/fujinet-5cardstud)
is the game reference. This AVR client uses original card tiles and the
Uzebox kernel font; it does not copy a platform client's artwork or source.
The server is built from the pinned upstream revision in `fujinet/sources.json`.
