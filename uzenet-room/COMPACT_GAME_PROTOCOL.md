# Compact game protocol

This profile is for small ESP8266/AVR games that cannot afford the UDP
lockstep client described in `README.md`.

The TCP connection still begins with the fixed password and probe tail. Set
`PROBE_MODE_TCP_GAMEPLAY` (`0x20`) in the probe mode. In this profile the
server's first reply is compact:

```
[RSVP_RESULT 0x36][rsvp_id][local_slot]
```

An `rsvp_id` of zero means that no externally arranged RSVP was found. A boot
probe without `NET_WANTED` can occupy only a slot reserved for that identity
in an armed RSVP. It cannot take an arbitrary open slot.

For a two-player game that should join an RSVP, join any matching open room,
or create a room when neither exists, send
`PROBE_MODE_JOIN_ANY_DEFAULT` (`0xAB`). This mode also selects compact TCP
gameplay, so no second gameplay port or UDP setup is required.

## Room lifecycle

Client to server:

| Message | Bytes | Meaning |
|---|---:|---|
| `JOIN_ANY 0x25` | 1 | Join an eligible open/armed room for this ROM, or create one using the default profile |
| `MATCH_READY 0x27` | 3 | Command, rules byte, match-points byte |
| `MATCH_DONE 0x33` | 1 | This client completed the match and wants another setup/rematch |
| `LEAVE_ROOM 0x32` | 1 | Leave the RSVP |

Server to client:

| Message | Bytes | Meaning |
|---|---:|---|
| `RSVP_RESULT 0x36` | 3 | Command, RSVP id, stable local slot |
| `MATCH_START 0x41` | 6 | Command, slot count, local slot, seed, rules, match points |
| `ROOM_RETURN 0x42` | 1 | All players completed; return to setup |
| `ROOM_LEFT 0x80` | 1 | A peer left or the room was aborted |

Seat zero supplies the shared rules and match-points values. The server starts
only after all assigned human seats are ready. It supplies the same seed and
settings to every client.

`test_eeprom_matchmaking.py` is the end-to-end contract test for this path. It
creates two real SQLite device codes, authenticates both through the Identity
daemon, verifies automatic create/join behavior, and checks both
`MATCH_START` responses.

## Authenticated high scores

Single-player titles can submit records over normal Room **tunnel 7** without
joining or completing a multiplayer match. Room derives the authenticated user
and eight-byte ROM ID from the connection. A one-board game sends only:

```text
[F7][05][10][score:u32]
```

The score is a big-endian unsigned 32-bit value. Board 0 is the default board.
For multiple categories/difficulties use:

```text
[F7][06][11][board:u8][score:u32]
```

The database stores a given `(user, ROM, board, score)` only once. Repeating the
exact same numeric score is therefore idempotent; another authenticated user can
still tie that score, and a different score by the same user is a new entry.

Boards are configured independently as **higher is better** (points) or **lower
is better** (times/moves). Board 0 works without prior configuration and defaults
to higher-is-better. Optional `[12][board][count]` requests the top 1..8 entries.
See `../uzenet-score/README.md` and `uzenet_compact_protocol.h` for response
layouts and canonical constants.

## Per-game Elo ratings

Rated games use normal Room **tunnel 7** (`0xF7`). Ratings are scoped to the
authenticated account and the connection's eight-byte ROM ID. A game never
sends an opponent UID, username, ROM ID, or existing rating.

For a two-human running match, each client reports only its own outcome:

```text
[F7][03][01][rsvp_id][0]   loss
[F7][03][01][rsvp_id][1]   draw
[F7][03][01][rsvp_id][2]   win
```

Room waits for complementary reports from both authenticated seats. The first
report normally receives `[F7][02][80][01]` (WAITING). Once both reports agree,
both receive SUBMITTED and Room sends exactly one authoritative match record to
`uzenet-score`. Contradictory reports return CONFLICT and do not alter ratings.

After persistence each player receives a result containing its new Elo, signed
delta, opponent Elo and games played. The default policy is starting Elo 1200
and K=32, independently configurable for each ROM ID. Equal new players therefore
move to 1216 and 1184 after a decisive game.

Games should report the result before `MATCH_DONE`. Optional `[02]` SELF and
`[03][count]` TOP commands query the current connected ROM without transmitting
the ROM ID from the AVR. Canonical constants and response layouts are in
`uzenet_compact_protocol.h` and `../uzenet-score/README.md`.

Only two authenticated human seats are rated in V1; CPU, self-play and 3/4-player
matches are explicitly unrated.

## Trusted asynchronous gameplay

There is deliberately no lockstep barrier. Each client applies its local input
immediately and is authoritative for its own player.

Client to server:

| Message | Bytes | Meaning |
|---|---:|---|
| `PAD_DATA_SIMPLE 0x3C` | 3 | Command, pad high byte, pad low byte; sent only when input changes |
| `PLAYER_DIED 0x3D` | 1 | The sender's own player died |

Server to peers:

| Message | Bytes | Meaning |
|---|---:|---|
| `PAD_DATA_SIMPLE 0x3C` | 4 | Command, authoritative slot, pad high byte, pad low byte |
| `PLAYER_DIED 0x3D` | 2 | Command, authoritative slot |

The server derives the slot from the authenticated connection; clients cannot
claim another player's slot. It relays events immediately and does not
simulate movement, hazards, collision, or death.

At 60 Hz, continuously changing input costs 180 bytes/s upstream and 240
bytes/s downstream per peer. Normal play is lower because pad messages are
change-only.

## Gameplay profiles and sidecars

The wire protocol is generic and selected by ROM/version. `uzenet-room` owns
identity, RSVP membership, stable slots, readiness, transport, and the default
trusted relay profile.

Do not require a custom process for every game. Server deployments should
offer reusable profiles:

- trusted asynchronous relay (this protocol);
- deterministic lockstep/UDP;
- optional game-specific sidecar.

A game-specific sidecar is appropriate only when the server must validate or
transform events, persist game state, support spectators, or run a simulation.
The room process should translate the compact wire messages into its internal
sidecar envelope, including authenticated UID, ROM, RSVP id, and slot. That
keeps sidecar framing and routing costs off the AVR wire.

## Passive ownership beacon and opt-in connection information

After certificate/Identity authentication, Room automatically emits only the four-byte ownership beacon `!M network_mask local_mask`. Before a ROM owns any RSVP seats the masks are both zero. `network_mask` identifies currently connected human/network seats; `local_mask` identifies the subset owned by this physical certificate/device. No larger metadata is broadcast automatically, so a tiny AVR may clear UART at any time and resynchronize on one fixed record.

One physical ESP/Uzebox should have one certificate. An account may own any number of device certificates. Account UID remains the security/permission identity, while the full SHA-256 certificate public-key fingerprint is the device identity used to bind/reclaim RSVP seats. A connection may own several seats; additional local seats are explicit guest seats under the same authenticated account and inherit that account's permissions. They are not independent authenticated users.

Before ROM identification a couch-capable client may send `SET_LOCAL_COUNT` (`0x2C`) plus a count from 1 through 4. Omitting it means one local player. Room reserves the requested group atomically. MegaBomber supports 1 or 2 ordinary SNES pads directly and auto-detects an NES Four Score connected through both controller ports for up to 4 local players. Room reserves the requested group atomically.

Clients that want generic Room metadata may send `INFO` (`0x21`) while outside fixed gameplay. Room replies exactly once with `!I`, an unsigned one-byte payload length, then that payload. Protocol v1 uses 10 payload bytes and Room caps this class at 16 bytes, so the complete v1 reply is only 13 bytes. A game such as MegaBomber need not implement `INFO` or `!I` at all.

Player names are also opt-in and individually bounded. `PLAYER_NAME` (`0x22`) is followed by a zero-based player slot and requested width 1..13. Room returns `!P`, slot, width, then exactly `width` display bytes, so even the longest reply is only 17 bytes. Accounts register full (up to 13), 10-, 7-, and 4-character game names; Room asks Identity for the longest registered form that fits the requested width instead of blindly truncating the full name. Widths below four use the 4-character alias truncated to fit. Local guest seats are labeled as guests (for example `D3THADD3R-G1`, `GUEST1`, or `GST1` depending on available width). Room never pushes a full roster unexpectedly.

The v1 `!I` payload is: protocol version, connection epoch, 16-bit capability bitmap (little endian), one-based primary seat or zero, RSVP state, connected-human count, open-slot count, flags, and one reserved byte. The connection epoch changes when the server-side authenticated connection is recreated. More complex or large data uses an explicit requested/synchronized data transfer instead.

## Stateless fixed-slot deterministic profile

MegaBomber uses Room as the stateful side of a deliberately small AVR protocol. An enrolled ESP may establish saved TLS long before a game runs. After certificate/Identity authentication Room repeats `!M 00 00`. MegaBomber optionally states its local-player count, identifies `MEGABMBR`, and then receives repeated `!M network_mask local_mask`. It stores no RSVP id and does not ask which seats it owns. Random matchmaking has a minimum of one human: a lone client may start immediately while the other three active bomber slots run deterministic replaceable bots.

`MEGABMBR` declares `input_bytes=1`, `max_players=4`, and `FIXED_SLOTS` with `SET_INPUT_FORMAT` (`0x29`). The declaration is idempotent. Room owns the format in the RSVP, so reconnecting clients cannot change a running match by accident.

`MATCH_READY_EX` (`0x28`) carries MegaBomber's five setup bytes. When every currently seated physical client is ready, Room pushes one fixed `STATE` record (`0x43`): epoch, network-player mask, input width, max players, PRNG seed, and the five authoritative setup bytes. `STATE_ACK` (`0x2B`) suppresses repetition. A same-game ROM flash sends `GAME_HANDOFF` (`0x2A`); Room keeps UID, device-bound local seat mask, and RSVP, clears that client's state ACK, and resumes repeated `!M` + `STATE` so the child ROM can reconstruct network state after flushing UART.

There is no `GAME_GO` wait. `GAME_LOADED` (`0x3F`, epoch) marks every seat owned by that physical client ready. MegaBomber's hot path is fixed in both directions:

```text
client -> Room: PAD_DATA  P1 P2 P3 P4
Room   -> client: FRAME_DATA P1 P2 P3 P4
```

The client zero-fills seats outside its `local_mask`; Room ignores unowned upload bytes. Room waits until every current network seat has one queued sample, combines the owning clients' bytes, and broadcasts one fixed four-slot frame. Slots not controlled by a connected network player are zero-filled downstream. One, two, three, or four local players therefore never change the gameplay parser or packet length.

MegaBomber packs D-pad, A, B, X and START into one byte. During online play all four bomber slots remain active: seats in `network_mask` consume Room input and all other seats run deterministic local bots, making those bot seats replaceable at a legal synchronization point. The console owning the lowest currently connected network seat is the setup authority; other consoles wait for its authoritative `STATE` rather than presenting editable rules.

A public running MegaBomber RSVP may reserve currently CPU/open seats for a newly authenticated device when `ALLOW_LATE_JOIN` is enabled. Reserved late-join seats appear in that device's `local_mask` but are deliberately absent from the current `network_mask`, so the running fixed-slot simulation does not change. Room withholds `STATE` from that pending device until every current gameplay client reaches an `ALLOW_JOIN` barrier. It then advances the epoch, adds the pending seats to `network_mask`, and broadcasts the new fixed `STATE` to everyone. Clients can detect joins by comparing old/new masks; no asynchronous join event is inserted into `FRAME_DATA`.

At a synchronization barrier clients send `SYNC` (`0x46`) with flags, a 16-bit little-endian payload length, and optional arbitrary payload. A physical console sends one barrier record for all seats in its `local_mask`. MegaBomber sends `ALLOW_JOIN` and zero bytes because its volatile world is discarded when it returns to setup. Other games may have one client attach a world snapshot while others send length zero.

## Server-side ROM profiles and buffering

Room may apply host-only gameplay policy from the authenticated eight-byte ROM ID. These policies do not change Identity and do not require every game to carry the same buffering cost. See `ROOM_GAME_PROFILES.md`.

For `MEGABMBR`, Room allocates 4096 one-byte input frames for each of four possible network seats (16 KiB per active RSVP). Deterministic samples are never silently discarded: exhausting a queue aborts the RSVP instead of desynchronizing clients. Per-RSVP frame assembly and per-client output are serialized so frames cannot overtake or byte-interleave across Room threads.
