# Quoridor protocol 14, build 1

Room ROM ID `FNQUORI1`. UzeNet Room tunnel 8 / UART tag F8. Request payload
12 bytes, state reply 88 bytes (8-byte header + 80-byte state). Leave/errors
reply with only an 8-byte header. UART adds `F8 length` around each payload.
Integers are little-endian; no JSON parser is required by a game client.

Request: `[14, sequence, localSlot, operation, table, revisionLo, revisionHi,
argumentCount, a, b, c, 0]`. Unused arguments and the final byte must be zero.
Slots 0–3 are local UzeNet identities, not player colors. Tables 0–3 need two
players; 4–7 need four. Player IDs are P1=0 (south→north), P2=1 (west→east),
P3=2 (north→south), P4=3 (east→west). Active masks are 5 or 15. Cell ID is
`row*9+column`, north at row 0. Fences use 8×8 anchor coordinates:

- Horizontal at `(row,col)` blocks north/south travel between rows row and row+1
  in columns col and col+1.
- Vertical at `(row,col)` blocks east/west travel between columns col and col+1
  in rows row and row+1.

| Operation | Code | Count / arguments |
|---|---:|---|
| STATE: join or poll | 1 | 0 |
| MOVE | 2 | 1: destination 0–80 |
| WALL | 3 | 3: orientation (0 horizontal / 1 vertical), row 0–7, col 0–7 |
| READY: rematch | 4 | 0 |
| LEAVE | 5 | 0 |
| CONFIG: host while waiting | 6 | 3: bot-player mask, level 0–2, speed 0–2 |
| FILL_START: host fills empty seats with bots | 7 | 0 |
| PASS: only if no pawn move or legal fence exists | 8 | 0 |

Only STATE joins a waiting table; human clients take the first unreserved chair.
Other operations except LEAVE require the exact observed revision. Wall legality
checks overlap, crossing and goal reachability for all active players, ignoring
temporary pawn occupancy for the reachability check. Movement considers pawns:
jump one adjacent pawn when the square behind is open; if blocked by wall, edge
or another pawn, move sideways around the adjacent pawn where allowed. Never
jump two pawns. First to reach the opposite edge wins. See README for the forced
pass convention; there are no voluntary passes or automatic repetition draws.

Response header: `[14, sequence, localSlot, status, 0, 0, stateSizeLo, stateSizeHi]`.
Status 0 succeeds, 1 rejects. Successful state size is 80 bytes:

| Offset | Field |
|---|---|
| 0 | WAIT=0, PLAYING=1, WON=2, LEFT=3 |
| 1 | Your player ID 0–3 |
| 2 | Current turn player |
| 3 | Required players, 2 or 4 |
| 4 | Active player mask, 5 or 15 |
| 5 | Human rematch-ready mask by chair |
| 6 | Winner player ID, or 255 |
| 7–8 | Revision |
| 9 | Human occupied-chair mask |
| 10 | Bot/reserved-bot mask by player ID |
| 11–12 | Bot difficulty / speed (0 Easy/Fast, 1 Normal, 2 Hard/Slow) |
| 13 | Host player ID |
| 14–17 | Pawn cells by player; inactive = 255 |
| 18–21 | Fences remaining by player; inactive = 0 |
| 22–29 | Horizontal fence anchors: 8 row bytes, bit = column |
| 30–37 | Vertical fence anchors, same encoding |
| 38–39 | Turn counter, wraps at 65535 |
| 40 | Last action: MOVE/WALL/PASS, or 0 |
| 41–43 | Last action arguments, zero padded |
| 44 | Starting player for this game |
| 45–55 | Legal destination bitset (bit cell ID), only on your live turn |
| 56–79 | Reserved zero |

An exact duplicate of an identity's most recent request returns its cached
response. Revisions also prevent reapplying an old action. After uncertain
delivery, poll STATE instead of replaying a mutation with a new sequence.
Maximum five new requests per second per identity; duplicates are exempt.
Sessions/seats expire after 180 seconds without requests. Poll every few seconds
while waiting, including while menus are open. Human departure during play ends
that table; it resets once all humans leave. State is in memory only.

Only the host may CONFIG or FILL_START while WAIT. Humans cannot be replaced;
reserved bot colors are skipped by joining humans. CONFIG does not start play.
FILL_START assigns every remaining empty color to Bot and starts. A full human
table starts automatically. The server selects a random starting player. Only
humans need to ready for rematches; bot configuration is retained.

Bots run authoritatively on the server. A request advances at most its own due
bot; the maintenance worker rotates across tables and advances one due bot per
tick, keeping fence searches from monopolizing the shared lock. Speed schedules
0.2/0.75/2 seconds plus computation/queue time. There are at most 128 sessions.

## Direct FujiNet HTTP

GET `/session` returns a 32-character lowercase hexadecimal bearer token.
GET `/request?session=TOKEN&data=HEX` sends 24 hexadecimal characters representing
the fixed 12-byte packet. Direct clients always use localSlot 0. Read the binary
8-byte header, then exactly 80 bytes on a successful state response; there is no
UART prefix. HTTP 403 means create a fresh session and explicitly rejoin. HTTP
400 rejects malformed requests; rule failures use HTTP 200 with binary status 1.
GET `/health` reports protocol 14. The bridge never retries mutations or follows
redirects. A deployment may prefix these paths, e.g. `/quoridor/session`; that
public route does not exist until an operator deploys it.
