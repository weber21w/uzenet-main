# Crazy Eights: shared HTTP service and Room protocol 11

Run `python server/crazy_service.py --port 8095`. The UzeNet sidecar bridge
connects only to loopback and maps each authenticated UID/local slot to a private
HTTP session. Direct FujiNet clients use the same service and tables. Private
hands, shuffled stock, turn rules and scores are all server-controlled.

## Requests

UART framing is `F8 0C` followed by exactly 12 bytes:

```text
[11, sequence, localSlot, command, table, revisionLo, revisionHi,
 count, card, declaredSuit, 0, 0]
```

| Command | Number | Arguments |
|---|---:|---|
| STATE / join | 1 | count/card/suit all zero |
| PLAY | 2 | count 2, card ID, suit 0–3 for eight or **255 otherwise** |
| DRAW | 3 | all zero; one card, turn retained |
| READY | 4 | all zero; next round/rematch |
| LEAVE | 5 | all zero |
| PASS | 6 | all zero; only empty stock and no legal play |

Both trailing bytes must be zero. The current 16-bit revision is required for
PLAY, DRAW, READY and PASS. Table indices 0–3 are four-human, 4–7 are practice
with three bots. Local slots 0–3 distinguish clients under one Room identity;
actual chairs are assigned in join order. Direct HTTP clients always use slot 0.

Card IDs are `suit*13 + rank`, suits **clubs 0, diamonds 1, hearts 2, spades 3**;
ranks two 0 through ace 12. Eights have rank index 6: IDs 6,19,32,45.
255 means no card/chair, or no suit declaration for a non-eight. Chair order
advances clockwise. The initial dealer is chair 0; chair 1 starts.

## Replies

`[11, sequence, localSlot, status, offsetLE16, totalLE16, data...]`.
Status 0 succeeds, 1 rejects. Offset is zero. Successful non-LEAVE operations
return one **96-byte** private state; LEAVE and errors have zero data.

| State offset | Size | Meaning |
|---|---:|---|
| 0 | 1 | WAIT 0, PLAYING 1, ROUND_OVER 2, MATCH_OVER 3, LEFT 4 |
| 1 | 1 | Your assigned chair 0–3 |
| 2 | 1 | Active chair or 255 |
| 3 | 1 | Required suit 0–3, or 255 while waiting |
| 4 | 1 | Top discard card, or 255 while waiting |
| 5 | 2 | Round number, little endian, first = 1 |
| 7 | 1 | Stock count 0–31 |
| 8 | 1 | Ready-chair bitmask |
| 9 | 2 | Revision, little endian |
| 11 | 4 | Remaining hand counts by chair |
| 15 | 1 | Occupied human chairs bitmask; bots excluded |
| 16 | 1 | Round winner, or 255 for no winner/blocked round |
| 17 | 1 | Match winner bitmask |
| 18 | 1 | Dealer chair |
| 19 | 1 | Consecutive passes 0–4 |
| 20 | 8 | Four uint16 cumulative scores, little endian |
| 28 | 8 | Four uint16 remaining-hand values at round end |
| 36 | 1 | Your hand count, up to 51 |
| 37 | 52 | Your sorted hand only, padded with 255 |
| 89 | 7 | Legal-card bitmask, little endian; bits index your hand |

Use the legal mask for input and highlighting; the server validates again.
The current suit can differ from the top eight's printed suit. A suit selection
is part of the same atomic PLAY request, never a separate network operation.
The stock is never revealed or recycled. Bots act until a human must decide.

## Local integration

`install_uzenet.py --uzenet-root PATH --browser` writes a reviewable patch into
`default/crazy-integration.patch`. `--apply` preserves `.before-crazy` backups,
adds opt-in `--crazy --crazy-port 8095` dispatch and optional browser allowlists,
and copies the HTTP bridge. It rejects occupied protocol 11. It never restarts
services or publishes the ROM; retain all existing sidecar game/socket flags.

For direct clients, expose the HTTP service through a reverse proxy at a fixed
base URL. Forward `/session`, `/request`, `/health` and `/` relative to that base.
Disable caching and query-string access logging on `/request`, whose URL contains
a session token. Apply the host's normal public connection/rate limits.

## Recovery and optional lobby

STATE every 1–2 seconds. The client waits at least 0.3 seconds between commands;
the service limits new commands to five/second per identity. Mutations use their
queued revision. A stale operation must be refreshed and explicitly chosen again.
After an uncertain PLAY or DRAW, fetch STATE instead of automatically repeating
it. The last exact request/reply is cached for 180 seconds, not persistently.

Inactive sessions expire after 180 seconds. Leaving an active round ends that
table's match; all humans must leave to reset it. State is in memory. Service
restart loses matches; bridge restart loses UID/slot-to-token mappings. There
are at most 128 sessions. Expired HTTP sessions fail without replaying a mutation.

`--lobby-config path/to/lobby.json` enables the optional publisher. Configure an
allocated Crazy Eights AppKey, public base URL and real client download URLs.
It POSTs four human-table records every 30 seconds, following the
[FujiNet lobby schema](https://github.com/FujiNetWIFI/fujinet-lobby/blob/main/server/README.md).
The example deliberately has an unset AppKey and no client URLs. No public
registration or AppKey reservation has been made.
