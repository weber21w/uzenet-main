# FujiNet Reversi for Uzebox

A two-player UzeNet adaptation with an 8 x 8 green board, black/white discs,
yellow cursor, legal-move hints and scores. Mode 5 uses 40 x 28 tiles; no sprites
or SPI RAM are required. Graphics and rules code are new implementations.

## Build

From `default/`, with AVR GCC, make, Python 3, the Uzebox kernel and packrom:

```sh
make UZEBOX_ROOT=/mnt/c/uzebox-master
```

Output: `default/FN_REVRS.UZE`. Override `PYTHON` and `PACKROM` for local paths.
`official-rom.json` supplies the build number and Room ID `FNREVRS1`. The
adjacent UzenetRadio bootstrap and silent mixer service UART during video
interrupts. Generated `tiles.inc` is included; `make_tiles.py` regenerates it.

## Play

- Left/Right: choose a local table or FUJINET SERVER before joining.
- Up/Down: choose a local identity slot before joining.
- A: join, place on a legal square, or request a rematch.
- Direction pad: move the board cursor.
- Select: leave; Start: retry connection or refresh after an error.

Black moves first. A placement must flank opponent discs between the new disc
and an existing own disc; all bracketed lines flip. A player with no legal move
passes automatically. When neither can play, the higher disc count wins; equal
counts draw. Local tables require both players to agree to a rematch. If an opponent departs or
times out, leave the table before joining again.

## Integration and validation

See [server setup and protocol](../../fujinet/integration/REVERSI.md).
Build 3 is published with local UzeNet tables 1-16. Two networked humans are
supported; local/computer modes are not included. The optional Atari TCP
adapter remains in the source, but the public ROM does not offer its
unconfigured table 17. Enabling that option requires a separately configured
endpoint and client build.

For an Atari rematch, coordinate with the other player: they choose Y at
"Same players go again?" while you press A. That protocol has no readiness
handshake. The stock Atari only shows its scoreboard when the board is full;
if neither player can move with empty squares remaining, leave and reconnect.

Rules tests cover all capture directions, illegal/stale moves, passes, draws,
complete games, rematches and expiry. Two actual CUzeboxEX ROMs are exercised
through a local UART bridge. Browser filter tests and live web emulator
bootstrap, join and leave pass. Physical hardware and a real Atari gameplay
run remain unverified.
A complete ROM match, equal final board, rematch and leave pass against an
independent Atari-protocol peer. The public server handshake was confirmed
with one brief two-client connection; gameplay tests use a local relay.
Build 3 was published on uzenet.us on October 24, 2026.

[Original reference](https://github.com/FujiNetWIFI/fujinet-apps/tree/880eb137f0c5f14cc0726117dcad45ac999630b5/reversi)
is pinned in `fujinet/sources.json`.

Public release validation and limits: [release report](../../fujinet/PUBLISHED-20261024.md).
