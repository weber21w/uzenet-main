# Hearts shared service, Room tunnel 8 / protocol 10

The protocol is independent of the Uzebox display. One authoritative service
deals/shuffles, keeps private hands, validates passing/cards, resolves tricks,
scores hands and runs bots. UzeNet is a bounded bridge to that HTTP service.

## Start locally

```sh
python server/hearts_service.py --bind 127.0.0.1 --port 8094
python server/install_uzenet.py --uzenet-root /path/to/uzenet-master --browser
# Inspect default/hearts-integration.patch, then add --apply to install.
```

The installer preserves `.before-hearts` backups and adds only opt-in
`--hearts --hearts-port 8094` dispatch, plus optional browser classification.
It rejects protocol-10 collisions. Add those flags to the existing sidecar
startup arguments while retaining the Room socket and all other games. No
service is started/restarted by the installer and it does not publish the ROM.

For direct FujiNet access, publish the HTTP service through the host's existing
HTTP(S) reverse proxy. Forward `/session`, `/request`, `/health` and `/` unchanged
relative to its public base URL. Disable caching and query-string access logging
on `/request`, since it contains a bearer session token. Use the host's normal
public connection/rate limits. Never let a browser ROM choose the bridge's
upstream host; it always connects to loopback.

## Requests

The UART envelope is `F8 0C` followed by exactly 12 bytes:

```text
[10, sequence, localSlot, command, table, revisionLo, revisionHi,
 count, card0, card1, card2, 0]
```

| Command | Number | Count and cards |
|---|---:|---|
| STATE / join | 1 | All zero |
| PASS | 2 | Count 3; three distinct owned card IDs |
| PLAY | 3 | Count 1; card0 chosen; card1/card2 zero |
| READY | 4 | All zero; next hand/rematch |
| LEAVE | 5 | All zero |

Unused arguments and the last byte must be zero. Tables are zero-based: 0–3
four humans, 4–7 one human plus three bots. Local slots 0–3 distinguish devices
under one authenticated Room UID; actual chairs 0–3 are assigned in join order.
Mutations require the current revision except LEAVE. Each new command increments
the one-byte sequence. A table starts automatically when its chairs fill.

**Cards:** `suit*13 + rank`. Suits 0 clubs, 1 diamonds, 2 hearts, 3 spades.
Ranks 0 two through 12 ace. Two of clubs is 0, queen of spades is 49.
255 means no card/chair. Chair order advances clockwise modulo four.

## Replies

`[10, sequence, localSlot, status, offsetLE16, totalLE16, data...]`.
Status 0 succeeds, 1 rejects an operation. There is one frame, offset zero.
LEAVE has zero data; every other successful reply has exactly **68 bytes**.
Rejected operations have zero data and never change hands or scores (lease
expiration still applies). The ROM checks sequence/slot/length and state fields.

| State offset | Size | Meaning |
|---|---:|---|
| 0 | 1 | WAIT 0, PASSING 1, PLAYING 2, HAND_OVER 3, MATCH_OVER 4, LEFT 5 |
| 1 | 1 | Your actual chair 0–3 |
| 2 | 1 | Active chair or 255 |
| 3 | 1 | Pass direction: left 0, right 1, across 2, hold 3 |
| 4 | 1 | Hearts broken 0/1 |
| 5 | 2 | Hand number, little endian, first = 1 |
| 7 | 1 | Completed tricks 0–13 |
| 8 | 1 | Current trick length 0–3 |
| 9 | 2 | Revision, little endian |
| 11 | 4 | Remaining hand sizes by chair |
| 15 | 1 | Occupied human-chair bitmask (bots excluded) |
| 16 | 1 | Ready-for-next-hand/rematch bitmask |
| 17 | 1 | Submitted-pass bitmask (no opponents' card values) |
| 18 | 1 | Match winner bitmask; ties allowed |
| 19 | 1 | Last completed trick winner or 255 |
| 20 | 8 | Four cumulative uint16 scores, little endian |
| 28 | 4 | Four penalties collected in this hand, before moon adjustment |
| 32 | 4 | Current trick chair IDs in play order, padded 255 |
| 36 | 4 | Current trick card IDs, padded 255 |
| 40 | 4 | Last completed trick chair IDs, padded 255 |
| 44 | 4 | Last completed trick card IDs, padded 255 |
| 48 | 1 | Your hand count |
| 49 | 13 | Your sorted cards; unused entries 255 |
| 62 | 2 | Legal-card bitmask over your hand indices, little endian |
| 64 | 1 | Your submitted pass count 0 or 3, while PASSING |
| 65 | 3 | Your submitted pass, otherwise 255; never an opponent's pass |

Passing is simultaneous: hands stay unchanged until all four submissions arrive.
After each played card, bots act until a human must decide. The just-completed
trick is retained separately so all clients can display it even after bots move.
The server's legal-card mask is sufficient for a thin Atari client; it does not
need a second Hearts rules engine. Scores are saturated at 65535, though normal
100-point matches end long before that.

## Recovery and lifetime

STATE polls about every 90 frames (1.5 seconds). Requests have a 0.3-second client
cooldown; new server requests are limited to five/second per identity/slot.
The server caches the last exact request/reply for 180 seconds. After an uncertain
PASS, PLAY or READY, fetch STATE rather than automatically repeating it.
Local passing selections survive background updates until the hand/phase changes;
they are not submitted until X. A queued action preserves its original revision.
If another player changed it first, refresh and explicitly choose again.

Inactive sessions expire after 180 seconds. Leaving an active match ends that
table's match for the remaining humans; all humans must leave to reset it. Waiting
tables can replace departed players. There are at most 128 sessions. State is
in memory; service restart loses matches, and bridge restart loses its private
UID/slot-to-token mappings. An expired HTTP token fails without replaying a move;
the next explicit STATE establishes a new bridge session.

## Optional FujiNet lobby

The service supports `--lobby-config path/to/lobby.json`, using the included
example. Supply an allocated Hearts AppKey, real client image URLs, and a public
service URL. It POSTs four human-table records every 30 seconds using the
[FujiNet lobby schema](https://github.com/FujiNetWIFI/fujinet-lobby/blob/main/server/README.md).
This is disabled by default, and the example deliberately has no usable AppKey
or client list. No public listing or AppKey reservation has been made.
