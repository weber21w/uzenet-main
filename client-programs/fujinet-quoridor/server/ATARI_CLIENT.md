# Atari 800 / FujiNet client contract

The HTTP authority owns seating, turns, fences, bot decisions and wins. An Atari
client can share a table with Uzebox without implementing UzeNet Room, ESP
commands, or a hardware adapter. This project provides the protocol and service;
it does not yet provide an Atari executable or a public deployment.

1. Configure the game-service base URL and zero-based table number. Open its
   `/session` endpoint through FujiNet N: HTTP and read 32 token characters.
2. Construct protocol-14 STATE: `[14,seq,0,1,table,0,0,0,0,0,0,0]`. Hex-encode
   those 12 bytes into 24 characters, then GET
   `/request?session=TOKEN&data=HEX` at the same base. The short URL and tiny
   packets avoid the large turn-path URLs used by Chinese checkers.
3. Read the 8-byte binary header and verify protocol, sequence, slot, status and
   size. Read 80 state bytes on success. Draw nine rows of nine cells, four
   optional pawns, and fences from the two 8-byte anchor maps.
4. Offer the pawn destinations in bytes 45–55. A fence can be previewed using
   local validation, or sent to the server and rejected safely if invalid.
   MOVE sends one cell; WALL sends orientation/row/col. Include the observed
   revision. A full local legality checker needs only a small board and 81-node
   BFS scratch storage; `rules.h` is portable C99, independent of graphics.
5. When the active human host, optionally configure bots with CONFIG, then use
   FILL_START to start early. Other clients observe server-controlled bots.
6. Poll while waiting and in menus. After uncertain delivery, refresh STATE
   rather than resending a new action. READY starts rematches once all humans
   are ready; LEAVE exits. Handle HTTP 403 by opening a new session and rejoining.

Coordinates, masks, wall orientation and jump rules are specified in
[PROTOCOL.md](PROTOCOL.md). The Atari can use a different graphics scale and
palette; no Uzebox tiles are part of the protocol. A table can contain Atari,
Uzebox, other HTTP clients and server bots. No AppKey is required for direct
connection. Lobby discovery/autolaunch needs an allocated AppKey and published
client downloads, neither of which is included yet. Real Atari N: I/O and
physical SNES/Hyperkin mouse operation still need hardware validation.
