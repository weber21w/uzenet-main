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
The server replies with `HEARTBEAT_ACK` echoing the caller's tag.

Current server timeout:

- 15 seconds of silence -> client dropped


## Public room browsing

This pass adds lightweight public-room discovery over the same UDP relay protocol.
Hosts may mark a room public or private at create time. Public rooms with only a host present are returned by `UZRLT_LIST_REQ`, so clients can browse and auto-join without manually typing the room code. Private rooms remain code-only and are not listed.
