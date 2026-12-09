# Room game profiles

`uzenet-room` is the public gameplay/control endpoint. It terminates the ESP8266's saved TLS connection, authenticates the client certificate through the private `uzenet-identity` socket, records the eight-byte ROM ID, assigns an RSVP/slot, and then owns matchmaking and gameplay transport.

Identity is deliberately not game-aware. It returns the authenticated user/device and permission mask only. Per-game transport policy belongs in Room because Room already owns the trusted ROM identity, RSVP, stable player slots, readiness, TCP/UDP transport and optional sidecar tunnels.

## Generic services

Room supports several reusable paths at the same time:

- compact trusted TCP relay for tiny games;
- UDP lockstep for games that want explicit frame numbers/redundant input;
- framed tunnels for services/sidecars;
- ROM-selected compact profiles for games that benefit from a specialized tiny wire format.

A custom sidecar remains appropriate when a title needs server simulation, persistence, spectators, validation, or substantial transformation. A game does not need a sidecar merely to choose a larger server-side input queue.

## ROM profile table

`room_game_profiles[]` in `uzenet-room-server.c` is the central policy table. Add an eight-byte ROM ID and host-side policy there. Unknown ROMs use `ROOM_GAME_PROFILE_GENERIC` and therefore keep the existing generic protocols.

The current specialized profile is:

| ROM ID | Profile | Input | Server FIFO |
| --- | --- | --- | ---: |
| `MEGABMBR` | `ROOM_GAME_PROFILE_PAIR8` | 1-byte pad, 4 fixed slots each direction | 4096 frames/player |

4096 frames is about 68.3 seconds at 60 Hz. Four one-byte seat queues consume 16 KiB per active MegaBomber RSVP. The Linux server intentionally spends RAM here so the AVR does not have to.

## Deterministic queue rules

The deterministic FIFO is host-side only. MegaBomber always sends five bytes upstream (`PAD_DATA`, P1, P2, P3, P4) and receives five bytes downstream (`FRAME_DATA`, P1, P2, P3, P4). A physical certificate may own several slots; it fills only its `local_mask` and zero-fills the rest. Room ignores unowned upload bytes and combines all owners. Unused/non-network downstream seats are zero-filled.

Room never silently drops a deterministic input. If a profile's queue fills, Room aborts the RSVP and sends the normal room-left event. A full 4096-frame MegaBomber queue indicates a failed/stalled peer rather than ordinary Internet jitter.

Frame-assembly handlers are serialized per RSVP, and all writes to each client TLS stream are serialized per connection. This guarantees consecutive `FRAME_DATA` records cannot overtake or byte-interleave with writes from another Room thread.

Client-side history remains a game decision. If an AVR title later needs a local multi-frame queue for prediction/latency hiding, its bulk queue should live in SPI RAM; that does not require reducing the Room-side queue.

## Device and guest ownership

Each physical ESP/Uzebox should use its own certificate. Multiple certificates may belong to the same UzeNet account. Room uses the account UID for permissions/reservations and the full certificate public-key SHA-256 as the persistent device key for seat binding and reconnect. A device may atomically own 1..4 player slots. Its first owned seat is the primary authenticated player; additional seats are local guests that inherit the same account permissions but are marked with guest indices rather than pretending to be separate authenticated accounts.

Room automatically advertises only `!M network_mask local_mask`. Optional names and metadata are request-driven and bounded, so the fixed gameplay stream never has to parse them.

## MegaBomber late admission

A `MEGABMBR` RSVP created for random play is public and may advertise CPU/open seats as late-joinable. A device arriving while the RSVP is already running may atomically reserve one or more such seats. Those seats are device-bound immediately for reconnect purposes, but Room does **not** add them to the current `tcp_network_mask`; the newcomer therefore cannot alter the live fixed-slot input stream. Its ownership beacon can intentionally show `local_mask` bits that are not yet present in `network_mask`.

When every current gameplay client sends `SYNC` with `ALLOW_JOIN`, Room admits the pending seats at that barrier, advances STATE, and only then includes them in `network_mask`. MegaBomber compares the previous and new masks and may request bounded player names for newly admitted bits to display a local join notice. No join/control packet is multiplexed into gameplay frames.

For setup/rule selection, the lowest currently connected network seat is authoritative. Other clients consume the resulting STATE and do not race to overwrite the descriptor. An ARMED/UzeSpy RSVP remains reservation-only: unrelated random clients cannot consume its apparently unused seats.
