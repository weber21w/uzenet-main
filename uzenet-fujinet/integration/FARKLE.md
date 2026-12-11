# Fujirkle adapter: tunnel 8, version 4

Build and run the pinned upstream server on Linux/WSL:

```sh
python3 fujinet/integration/prepare.py --game fujirkle
python3 fujinet/integration/run.py --game fujirkle --port 8091
```

The build-copy patch forces loopback binding and disables public lobby
registration even with GO_PROD enabled. It preserves the original checkout.
Pass `--go /path/to/go` to preparation when needed. Add `--farkle-port 8091`
to the existing adapter command with `--room-socket /run/uzenet/room.sock`.
Versions 1, 2 and 3 retain their existing protocols.

## Requests

Seven bytes: `04 sequence seat command table keepMask diceCount`.
Seats 0..3 are scoped by the authenticated Room user ID. Tables 0..3 are
Bar, Kitchen, two bots and four bots. Commands are 1 state/join, 2 ready
toggle, 3 roll, 4 bank, 5 leave.

For roll/bank, diceCount is 1..6 and keepMask is a nonzero bit mask bounded
by that count. Bit i selects die i for scoring. The adapter converts it to
the exact-length upstream mask string. Other commands ignore these two
fields. The original server rejects illegal selections without changing state.
The client previews scoring and drops queued moves when the displayed roll,
turn score, active player or round changes while a request is outstanding.

Replies use the shared header `version sequence seat status offsetLE16
totalLE16`. Status 0 is success and 1 is failure. Payloads contain at most
240 bytes. Leave has zero total length. Bounded requests, loopback-only HTTP,
no redirects/proxies, two-second timeout, four requests/second per identity,
128 cached identities, 120-second expiry, and most-recent identical request
deduplication follow the other adapters. Uncertain moves are never retried
automatically; refresh state first.

## State

The actual upstream binary serializer includes a status byte omitted from
its README's layout table. This adapter follows the code:

| Offset | Field |
| --- | --- |
| 0 | Player count |
| 1 | Table name, 21 bytes |
| 22 | Prompt, 41 bytes |
| 63 | Round: 0 lobby, 99 finished |
| 64 | Active player, 255 none; 0 local unless spectating |
| 65 | Seconds remaining |
| 66 | Spectator flag |
| 67 | Move bits: 1 roll, 2 bank |
| 68 | Status bit 1: bust |
| 69 | Turn score, uint16 LE |
| 71 | Current dice, 7 bytes |
| 78 | Already-scored dice, 7 bytes |
| 85 | Selectable mask, 7 bytes |
| 92 | Previous keep mask, 7 bytes |
| 99 | Player records: name[9], alias, ready, score uint16 LE |

State length is `99 + 13 * players`. The client bounds this to eight records
(203 bytes), including spectators; upstream permits six active players.
Dice strings contain digits 1..6; masks contain 0/1, followed by NUL padding.
Every selectable die can participate in a scoring combination, but arbitrary
subsets are not necessarily legal. Selecting the whole selectable mask is valid.

## Tests

```sh
python3 fujinet/integration/test_farkle.py
```

This starts an isolated server and completes a 10,000-point two-human game,
including roll/keep, banking, duplicate suppression, final round, return to
lobby, leave/rejoin, and invalid masks. Upstream's Go scoring/gameplay tests
also pass with `go test -tags purego ./...` in its server directory.

For the actual AVR ROM, start a fresh server on 8091, then on Windows:

```powershell
python fujinet/integration/test_farkle_rom.py --emulator C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox.exe --game-port 8091
```

The test uses a local UART bridge in place of authentication. Screenshots and
logs are written under `build/fujinet/fujirkle/`. Browser command filters are
tested with `python3 -m unittest test_farkle_gateway test_stud_gateway
test_radio_gateway` from `uzenet-browser/`. Browser selection recognizes
Room ID/embedded identity `FNFARKL1`, with gameplay permission required.

## Public deployment

Build 1 is published on uzenet.us as `FN_FARKL.UZE`, catalog ID 9.
`uzenet-farkle.service` runs the loopback server on port 8091;
`uzenet-fujinet.service` enables `--farkle-port 8091` alongside Stud on 8090.
The server does not advertise to the public FujiNet lobby.

Public guest WebSocket, authenticated Room tunnel and table-state checks pass
for both Fujirkle and Stud. The published Fujirkle ROM passed a live browser
run through library loading, guest login, AVR bootstrap, joining, readying,
scoring selection, banking and leaving. The downloaded ROM matches SHA-256
`ee23809a6df5f02ce3872900cbc4976c14ac566a9bb9f9064c15d558fee9863e`.
Backups are retained under `/home/ubuntu/releases/farkle-20261024/backup/`.
Physical hardware and mixed play with original FujiNet clients remain unverified.
