# Connect Four Room adapter (version 6)

Enable with `adapter.py --room-socket PATH --connect-four`, preserving the
other enabled game flags. No separate HTTP game server is needed. Tables live
in this adapter process and reset when it restarts. The original FujiNet
clients use direct TCP/6502; that protocol is not implemented here. No public
FujiNet game server or lobby is contacted.

The browser bridge accepts `connect-four-v1` with gameplay permission. The
website selects it from Room ID `FNCONN41` in catalog metadata or a ROM's
embedded UZROMID1 marker. Deploying requires the adapter, browser bridge and
website changes; this work does not modify the running server.

## Protocol

Room envelope: user ID uint16 big endian, tunnel uint8 (8), length uint16 big
endian. UART frame: `F8 length payload`.

Seven-byte request: `06 sequence seat command table argument revision`.
Seat 0..3 is scoped to the authenticated Room user, table is 0..15.

| Command | Meaning |
| --- | --- |
| 1 | Join/read state |
| 2 | Drop in argument column 0..7, using the displayed revision |
| 3 | Request rematch using displayed revision; both players must agree |
| 5 | Leave |

Reply: `06 sequence seat status offsetLE16 totalLE16 data`.
Status 0 succeeds; 1 means unavailable, rejected move or rate/capacity limit.
Offset is always 0. Leave and errors have zero data. Successful state is
64 bytes, so no chunking is needed:

| Offset | Meaning |
| --- | --- |
| 0 | Phase: 0 waiting, 1 playing, 2 finished |
| 1 | Local color: 1 red, 2 yellow |
| 2 | Current turn: 1 red, 2 yellow |
| 3 | Result: 0 none, 1 red win, 2 yellow win, 3 draw, 4 opponent left |
| 4 | Revision, incremented on start/drop/departure, modulo 256 |
| 5 | Rematch requests: bit 0 red, bit 1 yellow |
| 6 | Occupied seats: bit 0 red, bit 1 yellow |
| 7 | Reserved |
| 8 | 56 cells in top-to-bottom row-major order: 0 empty, 1 red, 2 yellow |

An identity may occupy only one table. A waiting table accepts a second player;
a finished table with a departed player requires the survivor to leave before
new pairing. Clients poll every half-second. Seats expire after 60 seconds
without requests. State and request caching are bounded to 16 two-seat tables
and 128 identities. Other requests require 200ms spacing per identity.
The most recent identical request returns its cached result. Drops require
both the player's turn and matching revision; uncertain moves are not retried
by the ROM, which displays an error and waits for Start to refresh.

## Tests

```sh
python3 fujinet/integration/test_connect_four.py
```

On Windows, with CUzeboxEX:

```powershell
python fujinet/integration/test_connect_four_rom.py --emulator C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox.exe
```

The latter drives two compiled ROMs through a local UART bridge sharing the
real table adapter. It substitutes Room authentication; logs and screenshots
are saved under `build/fujinet/connect-four/emulator/`.
From `uzenet-browser/`, run `python -m unittest test_connect_four_gateway`.
Production and physical-hardware tests remain outstanding.
