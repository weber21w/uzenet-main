# Morris protocol 20

All multi-byte values are unsigned little endian. Points are numbered clockwise around each square: NW=0, N=1, NE=2, E=3, SE=4, S=5, SW=6, W=7. Add 8 for the middle ring, 16 for the inner ring. The center is not a point. Edges follow each ring and connect corresponding odd points between adjacent rings. There are 24 points, 32 undirected edges, and 16 mills.

## HTTP

`GET /session` returns a 32-character lowercase hexadecimal session identifier as plain text. Keep it private. `GET /request?session=TOKEN&data=HEX` returns a binary reply. HEX is exactly 24 hex digits encoding the 12-byte request below. Direct HTTP always uses slot 0. Sessions expire after 180 seconds without activity, and capacity is 128. Unknown/expired sessions return HTTP 403; malformed URLs or envelopes return 400. Valid packets rejected by the game return HTTP 200 with reply status 1. `/health` is a plain-text liveness check.

Use a private loopback service behind HTTPS for public hosting. The service suppresses access logs so tokens do not appear in them. Rate limit: one new request per identity/slot per 0.2 seconds. Poll STATE every 1–1.5 seconds. Server timers advance bots independently of polling.

## Request (12 bytes)

`[20, sequence, slot, operation, table, revisionLo, revisionHi, argumentCount, a, b, c, 0]`

Sequence is an 8-bit client counter. UzeNet slots 0–3 are network identities, not game seats. Tables are 0–7. Zero every unused argument and padding byte. Obtain the current revision from STATE; every mutation except LEAVE requires that exact revision.

| Operation | Value | Arguments |
|---|---:|---|
| STATE | 1 | none; joins a waiting open seat on the first request |
| PLACE | 2 | point 0–23 |
| MOVE | 3 | source point, destination point |
| TAKE | 4 | captured point 0–23 |
| LEAVE | 5 | none; no revision required |
| CONFIG | 6 | bot seat mask, level 0–2, speed 0–2; waiting host only |
| FILL_START | 7 | none; host fills open seats with bots and starts |
| READY | 8 | none; finished-game rematch vote |

PLACE/MOVE can leave the same player to move with capture=1. Only TAKE is then legal. A successful TAKE completes the turn. Completing two mills in one action earns one TAKE. No turn is counted until any earned capture is complete.

## Reply

Header (8 bytes): `[20, sequence, slot, status, 0, 0, sizeLo, sizeHi]`. Status 0 means success, 1 rejected. Successful STATE and game mutations append exactly 64 state bytes, giving a 72-byte reply. LEAVE and errors have no payload and size 0. Match protocol, sequence, slot, status, reserved bytes, and size before loading state.

| State offset | Meaning |
|---|---|
| 0 | phase: WAIT=0, PLAY=1, WON=2, LEFT=3 |
| 1 | your game seat, 0 or 1 |
| 2 | player to move; after game over it is informational only |
| 3, 4 | fixed player count 2 and active mask 3 |
| 5 | human rematch vote mask |
| 6 | winner: 0=P1, 1=P2, 2=draw, 255=none |
| 7–8 | revision |
| 9 | human seat mask |
| 10 | bot seat mask |
| 11, 12 | bot level and delay setting |
| 13 | host seat |
| 14–37 | public board: 0=empty, 1=P1, 2=P2 |
| 38–39 | pieces remaining in each player's reserve |
| 40 | capture owed, 0 or 1 |
| 41 | consecutive quiet sliding/flying turns, 0–100 |
| 42–43 | completed turn count |
| 44, 45 | last moved source (255 for placement), destination; 255 if none |
| 46 | last captured point, 255 if none |
| 47 | flying-enabled mask; bits 0 and 1 |
| 48 | starting player for this game |
| 49–63 | reserved, zero |

All information is public. The server owns repetition history; the client need not store it for online play. Finished state remains until all humans vote READY; the next starter alternates. There are no automatic rematches.

The engine caches the exact most recent request per authenticated identity/slot and returns its original reply without applying it again. Use one request in flight. After a lost mutation reply, refresh STATE with a new sequence; do not blindly resubmit an action with a new sequence. LEAVE is safe to repeat. A stale revision or out-of-turn action is rejected. No client may change tables while seated; leave first.

## UzeNet

ROM identity `FNMORRI1`, build 1. The existing F8 bridge transports the same binary request as `F8 0C <12 bytes>`, and the 72-byte reply as `F8 48 <72 bytes>` (no-data reply `F8 08 <8 bytes>`). The adapter maps authenticated UzeNet user/slot pairs to direct HTTP sessions, rewrites the direct slot to 0 and restores the caller's slot in replies. Both transports reach the same service tables. Socket timeouts are two seconds; failed mutations are never retried by the adapter.
