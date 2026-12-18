# Fuji Battleships for Uzebox

An Uzebox client for the original FujiNet Battleships server, using the bounded
UzeNet FujiNet adapter. The ROM is `default/FNBATTLE.UZE` (8.3 filename).
No SPI RAM or SD payload is needed. This port is published on uzenet.us. Configure the saved UzeNet connection with UNTool.

## Controls

* Table selection: Left/Right chooses a table, Up/Down chooses a local seat,
  A joins. Use different seats for instances sharing one certificate identity.
* Lobby: Start sets ready/not ready. Select leaves.
* Placement: D-pad moves, B rotates, A places, X removes the last placement.
  Ships have lengths 5, 4, 3, 3, 2; overlaps and edge crossings are rejected.
  Placing the fifth ship submits the fleet.
* Battle: D-pad aims; A fires on your turn; B cycles player boards, including
  your own fleet. An attack applies to opponents as defined by FujiNet's rules.
* Select leaves the table. Start refreshes state after a network error;
  uncertain attacks are not automatically repeated.

The grid distinguishes water, ships, hits, misses and sunk ship cells. Your ships
are visible on your board; enemy ships remain hidden. The server controls turns,
bots, winner reporting and subsequent rounds. Input remains available while
background state replies arrive; replies are validated before replacing the board.

## Build

From WSL/Linux with AVR GCC, make and the Uzebox packrom utility:

```sh
cd /mnt/c/uzenet-master/client-programs/fujinet-battleship/default
make UZEBOX_ROOT=/mnt/c/uzebox-master
```

Uses kernel video mode 5 (40x28 color tiles, no sprites), the existing UzenetRadio UART bootstrap and its
UART-servicing PCM mixer. The PCM buffers remain silent. Tile graphics are
original grid artwork plus the Uzebox kernel's 6x8 font; no upstream game
artwork or client implementation is bundled.

The wider layout provides full control labels beside the grid and displays the
complete 32-character server prompt. The ROM uses about 11.8 KB flash and 3.4 KB
static SRAM; it still requires no SPI RAM.

## Local server and transport

From the UzeNet root:

```sh
python3 fujinet/integration/prepare.py --game battleship
python3 fujinet/integration/test_battleship.py
python3 fujinet/integration/run.py --game battleship --port 8089
```

The pinned upstream server runs on loopback with public lobby announcements
disabled, even with `GO_PROD=1`. Enable the handler on the existing Room sidecar:

```sh
python3 fujinet/integration/adapter.py --room-socket /path/to/room.sock \
  --game-port 8088 --battleship-port 8089
```

Fujitzee remains protocol 1; Battleships uses protocol 2 on the same tunnel 8.
See [protocol documentation](../../fujinet/integration/BATTLESHIP.md).

The automated server test plays a full two-human game through Room framing,
including misses, hits, sinking, winner data, duplicate requests and leave/rejoin.
`test_battleship_rom.py --emulator C:/path/cuzebox.exe` runs the shipping AVR ROM
against a fresh local server on port 8089, drives joypad input and saves screenshots.
Its local UART bridge substitutes the Room login handshake; it does not verify
certificate authentication, physical hardware or interoperability with an
original Atari/FujiNet client. These remain release checks. Sound effects and
public lobby discovery are not implemented.

Protocol references:
[original client](https://github.com/FujiNetWIFI/fujinet-battleship),
[pinned server](https://github.com/FujiNetWIFI/servers/tree/42d1b3344b2ef33a8aa04e9e4a1061501c9d0ecc/fujinet-game-system/battleship).

Public release validation and limits: [release report](../../fujinet/PUBLISHED-20261024.md).
