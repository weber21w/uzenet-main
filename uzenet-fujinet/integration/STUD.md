# 5 Card Stud adapter (version 3)

The original server runs separately on loopback. Its upstream checkout is
preserved; the build-copy patch disables public lobby registration and binds
only 127.0.0.1, including when GO_PROD is enabled. No public game server is
contacted by gameplay tests.

## Local setup (Linux/WSL)

From the UzeNet repository:

```sh
python3 fujinet/integration/prepare.py --game 5cardstud
python3 fujinet/integration/run.py --game 5cardstud --port 8090
```

`prepare.py --go /path/to/go` selects the compiler. With Room's existing
tunnel-8 socket configured, add `--stud-port 8090` to `adapter.py`; Fujitzee
version 1 and optional Battleships version 2 continue to use their own servers.
The adapter does not start game servers or configure Room automatically.

## Wire format

Room envelope: big-endian uint16 user ID, uint8 tunnel (8), uint16 length.
On UART the existing frame is `F8 length payload`.

Six request bytes: `03 sequence seat command table argument`.
Seats are 0..3, scoped by the authenticated Room user ID. Tables are
0 Basement, 1 Den, 2 two bots, 3 four bots, 4 six bots.

* Command 1: join/read state.
* Command 2: move. Argument 0 Fold (FO), 1 Check (CH), 2 Post (BB),
  3 low bet (BL), 4 high bet (BH), 5 Call (CA), 6 Raise (RA).
* Command 5: leave.

Moves use fixed codes rather than indices into a changing offer list. The
client only submits offered actions; the original server adjudicates them.
Displayed names and amounts come from the server.

Replies: `03 sequence seat status offsetLE16 totalLE16 data...`.
Status 0 means success; 1 means rejection or upstream failure. Each chunk
contains at most 240 data bytes. Leave returns total 0. State is the original
little-endian binary protocol: 154-byte header plus 33 bytes per player,
up to 418 bytes. Offsets:

| Offset | Field |
| --- | --- |
| 0 | Result string, 81 bytes |
| 81 | Round: waiting 0, betting 1..4, showdown 5 |
| 82 | Pot, uint16 |
| 84 | Active player, 255 means none; player 0 is local |
| 85 | Remaining move seconds |
| 86 | Spectating flag |
| 87 | Offered move count, at most 5 |
| 88 | Five 13-byte move records: code[3], label[10] |
| 153 | Player count |
| 154 | Player records: name[9], status, bet uint16, move[8], purse uint16, hand[11] |

Hands contain two-character rank/suit pairs; `??` remains concealed.
Strings are NUL-padded and lowercase. The client uppercases display text.
It assembles and validates complete states before replacing the visible state.

The adapter permits only fixed paths/tables/moves, uses loopback HTTP without
redirects or proxies, bounds response size and timeout, and caps cached
identities at 128 with 120-second expiry. Repeating the most recent identical
request returns cached frames, preventing a duplicate move while cached.
Other requests are limited to four per second per identity. This is not
durable exactly-once delivery; after an uncertain result clients refresh state.

## Tests

```sh
python3 fujinet/integration/test_stud.py
```

This starts an isolated server and checks Room framing, concealed cards,
two-human betting through showdown, cached duplicate moves, automatic next
hand, leave/rejoin, eight-player chunking, and invalid requests.

For the AVR test, start a fresh local server on 8090 and run on Windows:

```powershell
python fujinet/integration/test_stud_rom.py --emulator C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox.exe --game-port 8090
```

Logs, requests and screenshots go under `build/fujinet/5cardstud/`.
The ROM test supplies a local UART bridge in place of authenticated Room;
it does not establish production or real-hardware compatibility.

## Public deployment

Build 1 (`FN_5CARD.UZE`, Room ID `FN5STUD1`) is published on uzenet.us.
`uzenet-stud.service` runs the pinned loopback server on port 8090;
`uzenet-fujinet.service` connects it to Room's tunnel 8. Room requires
`gameplay.use` for that tunnel. The game server does not register with the
public FujiNet lobby or expose its HTTP port publicly.

The browser selects `stud-v1` for this ROM's catalog ID or embedded marker.
Its command filter accepts only the game's identity, link ping and six-byte
tunnel-8 requests. Gameplay permission is checked at login and periodically.
Other browser game and Radio protocols retain their existing paths.

The public test passed guest WebSocket authentication, Room replies and
chunked table state. The published ROM also passed a real browser run through
library loading, guest login, AVR bootstrap, joining, betting and leaving.
The public download matched the local build's SHA-256:
`e84ffa7ea8bfeec351107c10c52a7f2ae754eb707fa40f37cb78cca6d7ec5bd2`.
Deployment backups and the original Room binary are retained under
`/home/ubuntu/releases/stud-20261024/backup/` on the server.
