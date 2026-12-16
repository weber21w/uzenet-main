# UzeNet Relay Protocol v1

Minimal UDP rendezvous + relay protocol for CUzeBox / UzeNet.

## Goals

- One UDP port on the server.
- Room-code host / join flow.
- Give each peer the other peer's public endpoint for UDP hole punching.
- Keep server relay available as a fallback path.
- Stay small and easy to implement in C on both ends.

## Scope of this version

- IPv4 and IPv6 peer metadata.
- 2 peers per room: host + guest.
- In-memory rooms only.
- No authentication yet.
- No TURN/STUN/ICE complexity.

## Header

All packets begin with `uzrl_header_t`.

- `magic_be` = `UZRL`
- `version` = `1`
- `type` = packet type
- `flags` = packet flags
- `header_len` = `sizeof(uzrl_header_t)`
- `session_id_be` = server-assigned client session ID, or `0` before assignment
- `room_id_be` = server-assigned room ID, or `0`
- `seq_be` = caller-owned sequence, currently passed through but not interpreted by server
- `payload_len_be` = payload bytes
- `reserved_be` = `0`

## Packet types

### Client -> server

- `CREATE_REQ (0x10)`
- `JOIN_REQ (0x11)`
- `HEARTBEAT (0x12)`
- `LEAVE (0x13)`
- `PUNCH_OK (0x14)`
- `RELAY_DATA (0x20)`

### Server -> client

- `ROOM_CREATED (0x30)`
- `ROOM_JOINED (0x31)`
- `PEER_INFO (0x32)`
- `PEER_LEFT (0x33)`
- `PUNCH_STATUS (0x34)`
- `RELAY_FROM_PEER (0x35)`
- `HEARTBEAT_ACK (0x36)`
- `ERROR (0x3F)`

## Create / join payload

`CREATE_REQ` and `JOIN_REQ` both use `uzrl_room_req_t`:

- `room_code[8]`
  - blank for random room on create
  - required on join
- `app_id_be`
  - intended for ROM CRC / title hash / session content hash
- `name[16]`
  - player name
- `want_direct`
  - `1` if the client wants peer direct mode
- `want_relay`
  - `1` if the client wants relay fallback / relay-only mode

## PEER_INFO payload

`PEER_INFO` uses `uzrl_peer_info_t`.

Legacy-compatible prefix:

- `peer_session_id_be`
- `peer_ipv4_be`
- `peer_port_be`
- `peer_seat_index`
- `flags`
- `peer_name[16]`

Extended fields:

- `addr_family`
  - `0` = unknown
  - `4` = IPv4
  - `6` = IPv6
- `addr_len`
  - `4` for IPv4
  - `16` for IPv6
- `peer_addr[16]`
  - raw network-order address bytes

For IPv4 peers:

- `peer_ipv4_be` remains valid for old clients
- `addr_family=4`, `addr_len=4`, and `peer_addr[0..3]` contain the same address

For IPv6 peers:

- `peer_ipv4_be=0`
- `peer_port_be` is still valid
- `addr_family=6`, `addr_len=16`, and `peer_addr[0..15]` contain the IPv6 address
- `flags` also includes `UZRL_FLAG_PEER_IPV6`

## Typical flow

### Host

1. Send `CREATE_REQ`.
2. Receive `ROOM_CREATED` with assigned `session_id` and `room_id`.
3. Wait for `ROOM_JOINED` + `PEER_INFO`.
4. Begin sending UDP punch packets directly to the peer.
5. Optionally send `RELAY_DATA` through the server until direct mode is confirmed.

### Guest

1. Send `JOIN_REQ` with room code.
2. Receive `ROOM_JOINED` with assigned `session_id` and `room_id`.
3. Receive `PEER_INFO`.
4. Begin sending UDP punch packets directly to the peer.
5. Optionally send `RELAY_DATA` through the server until direct mode is confirmed.

### Direct-path confirmation

Once a client sees valid direct peer traffic, it should notify the server with `PUNCH_OK`.
When both sides have done that, the server reports `PUNCH_STATUS.direct_established = 1`.

## Relay fallback

A client may keep sending gameplay payloads with `RELAY_DATA`.
The server forwards them to the other peer as `RELAY_FROM_PEER`.

For v1, relay forwarding is deliberately dumb:

- no reliability layer
- no fragmentation
- payload forwarded as-is
- max payload target: <= 1200 bytes

## Heartbeat / timeout

Clients should periodically send `HEARTBEAT`.
The server replies with `HEARTBEAT_ACK` echoing the caller's tag:
`echo_tag(4) server_time_ms(4) watchers(2) reserved(2)`. `watchers` is how
many are watching the room's match stream (spectators heard from in the last
10 seconds), so both players can show it. Older relays send only the first
8 bytes.

Current server timeout:

- 15 seconds of silence -> client dropped
- 35 seconds for a player in a match being played (both seats taken), so a
  dropped connection can come back (emulators wait 30 s for each other)

## Coming back after a dropped connection

A client's session id is its seat: the relay takes packets that carry it,
from any address, as that client's, and from then on sends to the new
address. When a player in a match being played comes back from a new
address, the relay sends `PEER_INFO` again to both players with the new
endpoints, so a direct path can be punched again; until then they play
through the relay. The other player learns the session id from `PEER_INFO`;
nobody else is told it.


## Public room browsing

This pass adds lightweight public-room discovery over the same UDP relay protocol.
Hosts may mark a room public or private at create time. Public rooms with only a host present are returned by `UZRLT_LIST_REQ`, so clients can browse and auto-join without manually typing the room code. Private rooms remain code-only and are not listed.


## Emulator lobby

The emulator lobby lists netplay matches between emulators (CUzeboxEX, native
or in a browser). It is separate from Uzenet gameplay. A lobby match is an
ordinary public room, so joining, punching and relaying work as above.

### Creating and joining with a version

`CREATE_REQ` and `JOIN_REQ` may carry `uzrl_room_req_v3_t`: the v2 request
(`uzrl_room_req_t`, `room_flags`, `game_title[48]`) followed by
`emu_version[32]`, the emulator's version name (CUzeboxEX `VER_NAME`). Older
relays read only the prefix they know.

- A `CREATE_REQ` whose `room_flags` include `PUBLIC_ROOM (0x10)` and
  `EMU_LOBBY (0x20)` makes a lobby match. Its `app_id` is the ROM CRC.
- A `JOIN_REQ` to a room created with a version must give a compatible
  version. Otherwise the relay answers `ERROR` with code `VERSION_MISMATCH (10)`
  and the text `VERSION MISMATCH: HOST HAS <version>`. The room-full and app
  checks still apply.
- Compatible: a version may end in `+` and 8 hex digits, the emulator's
  compatibility key (CUzeboxEX sends `<release>+<key>`, for example
  `v2026.12.12.1+3F0A19C2`; the release part is shortened to fit). Builds with
  the same key emulate identically. Two versions that both carry a key are
  compatible when the keys are equal (any letter case), whatever the release
  part. Otherwise they must be the same text, as before.
- A `CREATE_REQ` may instead carry `uzrl_room_req_v4_t`: v3 followed by
  `note[32]`, a short printable-ASCII note from the host ("best of 3") that the
  lobby list shows with the match.

The relay limits how many rooms one IP address hosts at once
(`--max-rooms-per-ip`, default 4). A `CREATE_REQ` over the limit gets `ERROR`
with code `TOO_MANY_ROOMS (11)`. A host that opens a new room leaves its old
one first, so this only stops one address from filling the lobby. Addresses
given with `--gateway` (the WebSocket gateway, which carries many browsers
from one address and limits them itself) are exempt.

### `LOBBY_LIST_REQ (0x16)` -> `LOBBY_LIST (0x38)`

Request payload, `uzrl_lobby_list_req_t` (40 bytes):

- `app_id_be`: ROM CRC to match, or `0` for any game
- `offset_be`: first match to return
- `limit`: matches to return, at most 8 (`0` means 8)
- `flags`: `INCLUDE_FULL (0x01)` also lists matches that a guest has joined
- `emu_version[32]`: version to match (compatible versions, as for
  `JOIN_REQ`), or empty for any

Matches whose host the relay has not heard from for 7 seconds are left out
(emulators send a heartbeat every 3 seconds), so a match whose host closed the
emulator or lost its connection disappears before the 15 second timeout ends
it. Matches are ordered oldest first. The reply, `uzrl_lobby_list_resp_t`, carries
`total_be` (all matches that pass the filters), `offset_be`, `count` and then
`count` entries of `uzrl_lobby_entry_t` (144 bytes each); only those entries are
sent:

- `room_code[8]`, `host_name[16]`, `game_title[48]`
- `app_id_be` (ROM CRC), `emu_version[32]`
- `age_s_be`: seconds since the match was created
- `member_count`
- `flags`: `PUBLIC_ROOM | EMU_LOBBY`, plus `IN_PROGRESS (0x40)` once a guest has joined
  and `SPECTATE (0x80)` when the host streams the match (see Spectating)
- `note[32]`: the host's note, empty if none

A relay without the lobby answers `ERROR` (`UNSUPPORTED`). Lobby matches also
appear in the older `LIST_REQ` public-room list.

**New release entry.** The relay remembers the newest CUEX release it has seen
in a version sent with `CREATE_REQ`, `JOIN_REQ` or `LOBBY_LIST_REQ`. It takes
only names that are just a release (`v2026.12.13` or `v2026.12.13.1`) plus a
compatibility key, and it ignores any release dated after tomorrow. A client
that gives an older release and can't play the newest one sees no matches from
it, because other versions aren't listed. That client gets one extra entry,
last on the first page (`offset` 0, if `limit` leaves room) and not counted in
`total_be`:

- `room_code` `UPDATE1` (generated codes never contain a `1`)
- `game_title` `CUEX <release> IS OUT`, `host_name` `LOBBY`
- `app_id` 0 and the newest `emu_version`
- `note` `UPDATE TO SEE MOST MATCHES`

`JOIN_REQ` for `UPDATE1` answers
`ERROR` (`VERSION_MISMATCH`) "NEW CUEX: GITHUB.COM/WEBER21W/CUZEBOX-EX", which
the emulator shows. The relay learns from clients only, so after a restart
it shows no entry until a client on the newest release lists, hosts or joins.

### `LOBBY_CHAT_REQ (0x17)` -> `LOBBY_CHAT (0x39)`

The lobby chat: one public channel per relay, kept in memory (the last 64
messages, for an hour at most). No session is needed.

Request payload, `uzrl_lobby_chat_req_t` (144 bytes; the first 140 alone are
an ordinary message, as older clients send):

- `after_id_be`: the last message id the client has, or `0`
- `name[16]`: the sender's name (only used when posting; empty becomes `Player`)
- `text[120]`: a message to post first, or empty to only fetch. Characters
  outside printable ASCII become spaces and outer spaces are removed.
- `flags`: `WANTED (0x02)` makes the post a request for a game: `text` is the
  game's title (47 characters at most) and the relay posts
  `wants to play <title>` with `flags` `WANTED`. One a minute per sender;
  more get `CHAT_LIMIT`.
- 3 reserved bytes

The reply, `uzrl_lobby_chat_resp_t`, carries `latest_id_be`, `count` and
`count` entries of `uzrl_chat_entry_t` (144 bytes each: `id_be`, `age_s_be`,
`flags`, a reserved byte, `name[16]`, `text[120]`), oldest first. With `after_id` 0, or an id above
`latest_id` (from before a relay restart), they are the newest 8; otherwise the
first 8 after `after_id`, and the client asks again while `latest_id` is past
the last one it got. Ids start at 1 and only grow while the relay runs.

Posting too fast gets `ERROR` `CHAT_LIMIT (12)`: each sender may post 4
messages at once and then one every 3 seconds, and the relay takes at most 60
a minute from everyone. A sender is an IP address; for a `--gateway` address,
the browser's address the gateway reported with `GATEWAY_CLIENT`, else the
gateway's address and port (one per browser). A relay started with
`--no-chat` answers `ERROR` `CHAT_OFF (13)`; older relays answer `UNSUPPORTED`.

A post is refused with `ERROR` `CHAT_REFUSED (14)` when its text or name
contains a word from the relay's `--chat-blocklist`, or its sender is blocked
(see `CHAT_ADMIN_REQ`), and with `NAME_TAKEN (15)` when another sender used
that name (any letter case) in the lobby in the last hour, in the chat or as a
match host. `Player` is everyone's. Hidden messages and everything from a
blocked sender are left out of replies.

When a public emulator lobby match opens, the relay posts a line itself, with
`flags` `MATCH (0x01)`: `name` is the host's name and `text` reads
`is hosting <title> - <note> - room <CODE>` (no note part when there is none),
always ending with the room code, which clients use to offer a join. The
title and note are shortened if needed, never the code. One sender's matches
are announced at most once a minute, the announcement counts against the
sender's chat limits, and none is posted with `--no-chat`. Hosting a match
also makes the host's name theirs, as posting does.

### Spectating: `STREAM_DATA (0x1A)`, `SPECTATE_REQ (0x1B)`

The host of a lobby match may stream it so others can watch. The stream is
the emulator's match replay (CUzeboxEX `documentation/match-replay-format.md`):
a header with the start state, then each frame's inputs. The relay only stores
bytes; it does not read them.

**Host -> relay.** `STREAM_DATA` carries `uzrl_stream_data_t`: `stream_id_be`
(any number but 0, new for each match), `offset_be`, `flags`, 3 reserved
bytes, then up to 1024 bytes of the stream. The relay takes it only from the
room's host. A piece is kept when it starts at or before the length the relay
has (the part it already has is skipped); a piece past that is ignored.
Either way the relay answers `STREAM_ACK (0x3B)`, `uzrl_stream_ack_t`:
`stream_id_be`, `length_be` (bytes it has), `spectators_be` (addresses that
asked for the stream in the last 10 seconds). The host resends from
`length` whatever was lost. A piece at offset 0 with a new `stream_id` (or
with `START (0x01)`) starts the stream again, for a new match in the room.

One stream holds 8 MB at most, and all streams together `--stream-budget`
MB (default 64; `0` turns spectating off). Past either, or with spectating
off, `STREAM_DATA` gets `ERROR` `NO_STREAM (16)` and the host stops
streaming. A stream stays 60 seconds after its host leaves, so spectators
who are behind can watch the end.

**Spectator -> relay.** `SPECTATE_REQ` carries `uzrl_spectate_req_t`:
`room_code[8]`, `stream_id_be` (0 for the current stream), `offset_be`,
then padding. No session is needed. The answer, `SPECTATE_DATA (0x3C)`
(`uzrl_spectate_data_t`), carries `stream_id_be`, `offset_be`, `length_be`
(the stream's length so far), `flags` (`LIVE (0x01)` while the host is in
the room), 3 reserved bytes, and the stream from `offset`: at most 1024
bytes and never more than the request's padding, so the relay never sends
more than it is sent. When `stream_id` names an older stream, the answer
starts at offset 0 of the current one. Without a stream the answer is
`ERROR`: `NO_STREAM` when the match exists but doesn't stream,
`ROOM_NOT_FOUND` when there is no such match.

The lobby list marks a match whose host streams with `SPECTATE (0x80)`.
`LOBBY_LIST_REQ` with `flags` `WATCHABLE (0x02)` lists only matches being
played that stream. With `flags` `WATCHERS (0x04)` the reply carries, after
the entries, one byte per entry: how many are watching it (0..255). Relays
from before this flag send the entries only, so read the bytes only when the
payload is long enough.

### Rankings: `RESULT_REPORT (0x1D)`, `RANKINGS_REQ (0x1C)` -> `RANKINGS (0x3D)`

The relay keeps, per game (`app_id`) and player name, matches played, wins,
losses and draws, in `state_dir/rankings.tsv` (written at most every 10
seconds and on exit; 4096 rows, the longest unseen dropped first). Names are
compared without case; the default name `Player` is not ranked. Names are
not accounts, so this is a friendly leaderboard, not a record.

**Played.** When the guest of a lobby room (`EMU_LOBBY`) leaves, or the room
closes, the match counts as played for both players if the guest was in it
for `--played-seconds` (default 60) or a result came.

**Host -> relay.** `RESULT_REPORT` carries `uzrl_result_report_t`: `result`
(`P1 (1)`, `P2 (2)` or `DRAW (3)`), 3 reserved bytes, `frame_be` (the match
frame it came at), `p1[16]` and `p2[16]`, the players' names. The relay
takes it only from the host of a lobby room with a guest, and only when the
two names are the room's host and guest (in either order; the host may be
player 2). A report for the same frame, or within 5 seconds of the last one
in the room, is ignored, so a host may send it more than once. No reply.

**Anyone -> relay.** `RANKINGS_REQ` carries `uzrl_rankings_req_t`: `app_id_be`
(0 for all games, adding up each name's rows), `offset_be`, `limit` (at most
8), a reserved byte, then padding. No session is needed. `RANKINGS`
(`uzrl_rankings_resp_t`) carries `total_be` (players ranked), `offset_be`,
`count`, 3 reserved bytes, then `count` entries of `name[16]`, `played_be`,
`wins_be`, `losses_be`, `draws_be`, ordered by wins, then played, then fewest
losses. The answer is never longer than the request's payload: the request
is padded for the entries it wants (8 + 32 bytes each).

### `GATEWAY_CLIENT (0x18)`

Sent by a WebSocket gateway on each of its UDP sockets, before anything else:
`uzrl_gateway_client_t`, `ip[48]`, the browser's address as text. The relay
uses it as the sender for chat limits, names and blocks. It takes it only from
`--gateway` addresses and ignores it from anyone else. No reply.

### `CHAT_ADMIN_REQ (0x19)` -> `CHAT_ADMIN (0x3A)`

Moderation, for `uzenet-relay-admin`. Payload `uzrl_chat_admin_req_t`:
`token[64]` (the contents of the relay's `--admin-token-file`), `op`, 3
reserved bytes, `id_be`, `minutes_be`. `op` is `LIST (1)` (the newest
messages with ids, senders and names), `HIDE (2)` message `id`, `BLOCK (3)`
the sender of message `id` for `minutes` (default 60; also hides everything
they said), `UNBLOCK (4)` everyone, or `STATS (5)`, the punch statistics
below for today, 7 and 30 days. The reply is a short text report. A
wrong token, or a relay without `--admin-token-file`, gets `ERROR`
`CHAT_REFUSED`.

### Punch statistics: `STATS_REQ (0x1E)` -> `STATS (0x3E)`

The relay counts how each pairing in a room connected: `direct` when both
players sent `PUNCH_OK`, else `relayed`. A pairing counts when its guest
leaves (or another takes the seat) after staying `--pair-seconds` (default
10). Counts are kept per day (UTC) for 30 days in `state_dir/stats.tsv`.
Three kinds: `IPV4 (0)` and `IPV6 (1)`, pairings that could try a direct path
(IPv6 when both players reached the relay over IPv6), and `RELAY_ONLY (2)`,
pairings where a player asked for the relay only (browsers, or direct turned
off).

Request `uzrl_stats_req_t`: `days` (1..30, 0 = 7), 3 reserved bytes. Reply
`uzrl_stats_resp_t`: `days`, `kinds` (3), 2 reserved bytes, then `kinds`
`direct_be` counts and `kinds` `relayed_be` counts. Only `--gateway`
addresses (the lobby page) get a reply; anyone else gets none, so the request
can't be used to bounce packets at someone. Relays from before this answer
`ERROR` `UNSUPPORTED`.

### Browser clients

`uzenet-relay-ws` lets browsers use this protocol over WebSocket: each binary
WebSocket message is one datagram to or from the relay, through a UDP socket
of its own per connection, so the relay sees each browser as a separate
client. Browsers ask for relay only (`want_direct = 0`), so native peers never
try to punch to them. The 10-byte port announcement that Emscripten's socket
layer sends first (`FF FF FF FF 'p' 'o' 'r' 't'` + port) is dropped.

The gateway refuses (HTTP 403) a WebSocket from a page on another website:
the browser's `Origin` must name the host the request was sent to, or one of
`--allowed-origin` / `UZENET_RELAY_WS_ORIGINS`. Clients that send no `Origin`
(not browsers) are let through; they could use the UDP relay directly anyway.
