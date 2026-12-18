# Shared Blokus protocol 15

Game identity `FNBLOKU1`, build 1. HTTP defaults to loopback port 8099. Eight four-color tables numbered 0–7. Colors 0–3: blue upper-left, yellow upper-right, red lower-right, green lower-left. Blue always starts. All multibyte numbers are little-endian; positions are `row*20+column`.

## HTTP / FujiNet N:

GET `/session` returns a 32-character lowercase hexadecimal token, plain ASCII without a newline. GET `/request?session=TOKEN&data=HEX` accepts 12 request bytes encoded as 24 hex characters and returns binary protocol bytes. GET `/health` identifies the service. `/` and `/?table=N` are informational. Successful rule rejections use HTTP 200 with status 1; malformed HTTP requests use 400, unknown/expired sessions 403. Sessions and occupied seats expire after 180 seconds without activity, maximum 128 sessions. Poll roughly once per second, no faster than once per 200ms for new requests. The token identifies the player; keep it private and exclude query strings from access logs. Use HTTPS for a public service.

HTTP has no UzeNet framing. UzeNet uses Room tunnel 8 (`F8`, one-byte payload length). Requests and replies fit within one frame; the largest reply is 248 bytes. The bridge maps authenticated `(user, identity slot)` to a direct HTTP session, rewrites slot to 0 for HTTP, and restores the original slot on return. It never owns a second game state or retries a mutation.

## Request (12 bytes)

`[15, sequence, slot, op, table, revisionLo, revisionHi, count, a, b, c, 0]`

Slots 0–3 are identity slots, not colors. Direct HTTP clients use slot 0. Sequence is an 8-bit client counter. Zero all unused arguments and the final pad byte.

| Op | Name | Count | Arguments |
|---|---|---|---|
| 1 | STATE / join | 0 | Joins an empty non-bot seat during WAIT, otherwise polls |
| 2 | PLACE | 3 | a = pieceID*8+orientation; b/c = low/high anchor position |
| 3 | PASS | 0 | Only accepted when no unused piece fits anywhere |
| 4 | READY | 0 | Human rematch vote after completion |
| 5 | LEAVE | 0 | Releases this session's seat |
| 6 | CONFIG | 3 | bot color mask, level 0–2, pacing 0–2; host during WAIT |
| 7 | FILL_START | 0 | Host reserves all remaining seats as bots and starts |

All mutations except LEAVE require an exact current revision. Rule errors are atomic. Only the most recent exact request/reply per identity is cached; retrying it returns the same response without executing again. After an uncertain reply, poll STATE with a new sequence to learn what happened. Do not blindly resend a placement with a new sequence or guess its outcome. A different request supersedes the cache. A polling response may be followed by another player's move before your mutation reaches the service: on stale rejection, refresh and ask the player to confirm again.

## Reply

8-byte header `[15, sequence, slot, status, 0, 0, dataSizeLo, dataSizeHi]`, followed by 240 bytes of state on successful non-LEAVE operations. Status 0 means success, 1 rejected. LEAVE success and errors have no state (8 bytes total); successful state replies are 248 bytes.

| State offset | Meaning |
|---|---|
| 0 | WAIT 0, PLAY 1, WON 2, LEFT 3 |
| 1 | Your color 0–3 |
| 2 | Color whose turn it is |
| 3 | Color count, always 4 |
| 4 | Active color mask, always 15 |
| 5 | Ready human color mask |
| 6 | Winner mask, 0 until WON; multiple bits indicate a tie |
| 7–8 | Revision |
| 9 | Occupied human color mask |
| 10 | Reserved bot color mask |
| 11 | Bot level: Easy 0, Normal 1, Hard 2 |
| 12 | Bot pacing: Fast 0 (.2s), Normal 1 (.75s), Slow 2 (2s), plus search/queue time |
| 13 | Host color |
| 14–213 | 400 row-major board squares, two per byte: even cell low nibble, odd high; 0 empty, 1–4 color+1 |
| 214–225 | Four 21-bit used-piece masks, 3 bytes per color; top three bits zero |
| 226–229 | Last placed piece ID for each color, 255 before first placement |
| 230 | Permanently passed color mask |
| 231–234 | Four signed 8-bit scores, −89 through +20 |
| 235–239 | Reserved, zero |

## Piece identity and geometry

IDs 0–20 are generated free polyominoes in increasing size, with each size sorted by its canonical coordinate list under all eight transformations. Sizes are `1,2,3,3,4,4,4,4,4`, then twelve pentominoes. ID 0 is the monomino; ID 20 is X. `pieces.json` contains the exact `[21][8][size][x,y]` coordinates. `pieces.h` stores the same data in flash with five coordinate pairs per orientation padded `(255,255)`, plus `bSizes`. These files, not a font or display name, define the stable wire identity.

Orientation low two bits rotate the canonical coordinates counterclockwise in mathematical coordinates (with screen y down this looks clockwise). Bit 2 reflects x first, then rotates. Normalize by subtracting minimum x and minimum y; sort by x then y. Symmetric duplicate orientations are accepted. The anchor is the top-left of this normalized bounding box and need not be occupied. An anchor outside the 20×20 board, piece off board, used piece, overlap, own-edge contact or missing required corner contact is rejected.

The first piece must cover its assigned corner. Subsequent pieces need at least one diagonal same-color neighbor, and no orthogonal same-color neighbor. Opponent contact is unrestricted. A forced pass is permanent: later opponent placements cannot open previously unavailable space. After all colors pass, unused squares cost one point each; clearing the inventory earns +15, or +20 when ID 0 was last. Highest score wins, with ties. LEFT ends the current game; leave and rejoin after the table empties. There is no clock, resignation, takeback, voluntary pass or two-color team mode.
