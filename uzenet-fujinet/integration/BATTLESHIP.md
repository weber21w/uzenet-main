# Battleships tunnel protocol

Tunnel 8 preserves the Room envelope and uses version 2 for Battleships;
version 1 remains Fujitzee. The handler is enabled explicitly with
`adapter.py --battleship-port PORT`. The server address is always loopback,
with redirects and HTTP proxies disabled. Nothing contacts public game servers.

Requests are exactly ten bytes:

`[2, sequence, local_seat, command, table, arg0, arg1, arg2, arg3, arg4]`

Local seat is 0..3. Tables are 0 Cape Fuji (`r1`), 1 High Seas (`r2`),
2 one bot (`ai1`), 3 two bots (`ai2`), 4 three bots (`ai3`), 5 local test (`test`).
Identity is derived from Room's authenticated UID plus local seat.

| Command | Arguments | Upstream route |
| --- | --- | --- |
| 1 | none | state |
| 2 | arg0 = 0/1 | ready/0 or ready/1 |
| 3 | five ship origins | place/N,N,N,N,N |
| 4 | arg0 = 0..99 | attack/N |
| 5 | none | leave |

Ship origins 0..99 are horizontal, 100..199 vertical; sizes are 5,4,3,3,2.
The adapter rejects overlaps and out-of-bounds placements before calling upstream.
Every upstream request includes `bin=1&v=2`.

Replies use `[2, sequence, seat, status, offsetLE16, totalLE16, data...]` with
at most 240 data bytes. Status 0 succeeds; 1 reports an upstream/validation/rate
error. Successful leave has zero data. Lobby payloads have 59+10N bytes;
game payloads have 49+115N, maximum 509 for four players. During placement,
upstream's omitted empty board arrays are expanded to zero-filled 105-byte
board/ship arrays per player. Other fields retain their upstream byte layout.

The adapter retains the last reply per UID/seat for 120 seconds so an identical
request can be replayed without making the move twice. Other requests are limited
to four per second with at most 128 active entries. This is a last-request retry
cache, not persistent exactly-once delivery. The client refreshes state after
uncertain failures rather than automatically resending moves.

The server is a separate pinned checkout and disposable patched build, preserving
the original source. Build and launch with `--game battleship`; Fujitzee remains
the default for existing commands.
