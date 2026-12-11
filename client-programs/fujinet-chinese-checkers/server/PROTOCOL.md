# Chinese checkers protocol 13

ROM ID `FNCHNCK1`, build 2. Room tunnel 8, command 0xF8. Fixed request payload
130 bytes; response payload 152 bytes on success with state, 8 bytes for leave
or errors. UART adds `F8 length` around each payload. Integers are little-endian.

Request: `[13, sequence, localSlot, operation, table, revisionLo, revisionHi,
pathCount, path[121], zeroPad]`. Local slot 0–3 is an identity slot, not a color.
Tables are 0–7. Unused path bytes and final pad must be zero. Operations:

| Op | Meaning | Path count |
|---|---|---|
| 1 | STATE: join or poll | 0 |
| 2 | MOVE: atomic complete turn | 2–121, source then each landing |
| 3 | READY: rematch after a win | 0 |
| 4 | LEAVE | 0 |
| 5 | PASS: only with no legal move | 0 |
| 6 | CONFIG: host setup while waiting | 3: bot color mask, level 0�2, speed 0�2 |
| 7 | FILL_START: host fills all empty seats with bots and starts | 0 |

Only STATE joins an unreserved seat at a waiting table. Tables 0–1 need 2 players, 2–3 need 3,
4–5 need 4, and 6–7 need 6. Turn order follows active color number. Colors
are 1–6, with opposite target `(color+2)%6+1`. Masks: 2-player 9, 3-player 21,
4-player 27, 6-player 63. `geometry.json` lists the 121 axial `(q,r)` holes in
wire order. Neighbors add `(1,0),(0,1),(-1,1),(-1,0),(0,-1),(1,-1)`.
See README for the complete rules variant. No client-supplied board is trusted.

Reply header: `[13, sequence, localSlot, status, 0, 0, sizeLo, sizeHi]`.
Status 0 succeeds, 1 rejects. Successful state size is 144:

| Offset | Field |
|---|---|
| 0 | Phase WAIT=0, PLAYING=1, WON=2, LEFT=3 |
| 1 | Your assigned color, 1–6 |
| 2 | Current turn color |
| 3 | Required player count |
| 4 | Active color mask (bit color−1) |
| 5 | Rematch ready mask (bit chair, in join order) |
| 6 | Winning color, or 0 |
| 7–8 | Revision |
| 9 | Human occupied chair mask; bot seats are separate at 135 |
| 10–11 | Last committed source/destination, 255 before any move |
| 12–132 | All 121 holes, 0 empty or color 1–6 |
| 133–134 | Move counter, wraps at 65535 |
| 135–143 | Reserved zero |

MOVE, READY, PASS, CONFIG and FILL_START require the exact observed revision. Identical most-recent
requests return the cached reply; revisions prevent a stale move from applying
twice. The client never automatically replays a mutation after uncertain delivery:
it stops and explicitly polls to learn the current board. At most five new
requests per second per identity; duplicate retries don't consume this limit.
Sessions and seats expire after 180 seconds without requests. Poll at least every
30 seconds even while waiting; leaving/expiring during a game ends that table.
The table resets once all players leave. Maximum 128 sessions/identities.

## Shared bots (build 2)

CONFIG only succeeds for the host in WAIT. Its bot mask must be a subset of the
active colors and cannot include a human-occupied color. Reserved bot colors are
skipped by joining humans. CONFIG does not start a game. FILL_START sets every
remaining empty color to Bot and starts; it cannot remove or replace a human.
If every chair is human-occupied, joining the last human starts automatically.
No new seats may be claimed once playing. Settings are fixed until the table
resets. A rematch retains bot settings and starts when every human chair is ready.

Bots are authoritative server actors, never separate client sessions. The service
checks timers every 50 ms; Fast/Normal/Slow schedule a bot move after 0.2/0.75/2
seconds. A poll also advances a due bot. Each advance handles at most one bot per
table and schedules the next, so a chain of bot turns cannot monopolize a request.
A bot with no legal move passes. All normal rule, goal-entry and win checks apply.
An exact duplicate request returns the cached response; later polls reveal any
subsequent scheduled bot moves. A human leaving/expiring ends play, and an empty
human table resets, including bots. There is no mid-game bot takeover.

Build 1 clients required zero in the former reserved fields and must be upgraded
along with the service. The ROM ID, protocol ID and packet lengths are unchanged.

## Direct HTTP

GET `/session` returns a 32-character lowercase hexadecimal bearer token.
GET `/request?session=TOKEN&data=HEX` sends 260 hex characters representing the
130-byte request. Use localSlot 0. Body is the binary Room-shaped reply, without
the UART `F8 length` prefix. HTTP 403 means the token expired: create a new
session and explicitly rejoin. HTTP 400 rejects malformed encodings/requests;
game rule failures use HTTP 200 with status 1 in the binary header.
GET `/health` reports service health. No redirects are followed by the bridge.
Production proxies should suppress/redact query strings to keep tokens out of logs.
