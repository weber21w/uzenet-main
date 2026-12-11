# Shared Backgammon service and UzeNet bridge

The ROM uses the saved UNTool connection and the existing Room login/bootstrap.
There is no new hardware requirement. The bridge now forwards to the standalone
`backgammon_service.py` HTTP game service, following Battleship's architecture.
Direct FujiNet clients and Uzebox players share that service's tables, dice,
rules and scores. It uses **Room tunnel 8, protocol 9**; protocols 1–8 and the
existing ROM are unchanged. See [ATARI_CLIENT.md](ATARI_CLIENT.md) for direct
HTTP access and [DEPLOYMENT.md](DEPLOYMENT.md) for startup/lobby configuration.

## Install in the current service checkout

From this project, first inspect the generated diff:

```powershell
python server/install_handler.py --target C:/uzenet-master/fujinet/integration
```

Then install the module and opt-in dispatch flag:

```powershell
python server/install_handler.py --target C:/uzenet-master/fujinet/integration --apply
```

The installer preserves the pre-change `adapter.py.before-backgammon` and does
not restart any service. Add `--backgammon` to the existing sidecar's launch
arguments, retaining its Room socket and all other enabled game flags. For example:

```sh
python3 server/backgammon_service.py --port 8093
# In the existing sidecar's environment, retaining all existing flags:
python3 adapter.py --room-socket /path/to/room.sock --backgammon --backgammon-port 8093 [existing flags]
```

Use the existing deployment/restart procedure for that sidecar. Installing a
local checkout does not enable Backgammon on the public server. ROM ID and 8.3
filename are `FNBACKGM` and `FNBACKGM.UZE`; local play remains available without
connecting to UzeNet.

## Requests

UART framing is `[0xF8, 20, request...]`. Room supplies the authenticated UID;
clients cannot supply another player's identity. The payload is exactly 20 bytes:

`[9, sequence, localSeat, command, table, revisionLo, revisionHi, moveCount, moves(12)]`

Local seats are 0–3. Tables 0–7 are two-human rooms; 8–15 are server-practice
rooms, with the joining human as Blue and the computer as White. Screen labels
show tables 1–16. A player must leave before joining another table. Human room
colors are assigned in join order, independently of the local seat number.

| Command | Meaning |
| --- | --- |
| 1 | Join if necessary, then get state |
| 2 | Roll the dice (server-generated) |
| 3 | Commit the complete turn, including an empty forced pass |
| 4 | Offer a double before rolling |
| 5 | Leave; a live game is forfeited at the current cube value |
| 6 | Accept an offered double |
| 7 | Drop an offered double |
| 8 | Request a rematch; both humans must agree |

Move count is 0–4. Each move is `[source, destination, dieIndex]`, using Blue's
point numbering: 1–24, 25 = bar, 0 = off. The unused payload bytes must be zero.
The server replays the entire turn on a copy, validates every move and required
dice usage, and only then replaces the authoritative board. Partial or illegal
turns cannot change the table. All mutations except leave require the current
16-bit revision. The cube is bounded at 64; scores saturate at 65535. There is no
match-length/Crawford mode or persistent account score.

## Replies and state

Replies preserve the Room envelope:

`[9, sequence, seat, status, offsetLo, offsetHi, totalLo, totalHi, data...]`

Status 0 succeeds; 1 reports invalid/stale/rate-limited operations. Successful
leave has no data. Other replies contain one 71-byte state (offset zero).

| Offset | Size | Value |
| --- | --- | --- |
| 0 | 1 | Phase: 0 waiting, 1 roll, 2 moves, 3 cube offer, 4 won, 5 opponent left |
| 1 | 1 | Your color: 0 Blue, 1 White |
| 2 | 1 | Active player; during a cube offer this is the offering player |
| 3 | 1 | Winner, or 255 |
| 4 | 1 | Result multiplier 0–3 |
| 5–6 | 2 | Cube value, owner (0/1/2 = centered) |
| 7–8 | 2 | Rematch-ready bits, occupied-seat bits |
| 9 | 2 | Revision, little endian |
| 11–12 | 2 | Dice values |
| 13–14 | 2 | Remaining uses of each die |
| 15 | 4 | Blue and White session scores, little endian |
| 19 | 52 | Blue's 26 checker counts, then White's 26 counts |

The client validates lengths, sequence, seat, phase, dice, cube, checker totals
and point exclusivity before replacing its board. Background state polling does
not overwrite an unsubmitted local draft at the same revision. Undo remains local
until End turn. Opponent turns are never played by the client's local AI.

## Recovery and limits

Requests use a 0.3-second client cooldown, and the handler permits at most five
new requests per second per identity/seat. State polling occurs every 90 frames.
The handler caches each identity/seat's last exact request and reply for 120
seconds. Identical retries reuse that reply; this is not persistent exactly-once
delivery. The client never automatically repeats a turn or roll after a timeout.
Reconnect/Refresh checks authoritative state instead. Explicit refresh abandons
the local draft. The six-second client timeout keeps menus responsive.

The handler supports 16 rooms and at most 128 cached clients. Inactive players
expire after 120 seconds; a surviving opponent wins a live game by forfeit.
Sessions are in memory and do not survive a game service restart. The bridge
maps Room's authenticated UID plus local seat to a private HTTP session token.
A bridge restart loses this mapping; old seats expire after 120 seconds.
Saved-link reconnect within the lease retains the seat while the bridge runs.
The HTTP service serializes all game operations under one lock. An expired
session returns an error without repeating any mutation; the next explicit
STATE can establish a new session.

## Validation

`tests/test_online_server.py` covers complete human and practice games, cube
ownership/drop/rematches, atomic rejection, stale revisions, duplicates and leases.
With `BG_RULES_ORACLE` set to the built `tests/rules_oracle.exe`, legal moves are
compared with the actual C engine at every position across complete games.

`tests/test_http_game.py` plays a full game between a direct HTTP client and a
UzeNet bridge client, including rematch, cube handling, retry caching, session
isolation/expiration and lobby POSTs to an isolated mock registry.

`tests/test_net.c` tests the actual C packet parser, including oversized payloads,
bad boards, sequence mismatch, flow control and uncertain-turn timeouts.

`tests/test_online_rom.py --emulator PATH` drives the compiled AVR ROM through a
loopback Room/UART bridge. The bridge substitutes login authentication, then uses
the actual UzeNet HTTP bridge and standalone protocol-9 service. It tests join, undo, turn submission, doubling,
lost-reply recovery and leaving, with screenshots in `default/online-test/`.
This does not prove live certificate login, public deployment, physical hardware,
or third-party client interoperability.

`tests/test_online_pair_rom.py --emulator PATH` runs two AVR instances with
separate UID substitutes against one human table. It checks Blue and White
turns, remote hits, bar re-entry and both clients leaving. The same authentication
and hardware limitations apply.

`tests/test_room_sidecar.py --integration PATH` checks the installed sidecar's
actual opt-in dispatch, Room envelopes, UID isolation, forfeit and leave. It
uses an isolated Room socket, not the running service. On Windows builds of
Python without AF_UNIX, the test substitutes a loopback TCP socket connector;
the sidecar's parser, dispatcher and game handler remain unchanged.
