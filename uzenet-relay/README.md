# uzenet-relay

Minimal Linux UDP rendezvous + relay service for the UzeNet ecosystem.

This is intended for CUzeBox / UzeNet netplay where you want:

- room-code host / join
- UDP hole punching attempt
- server relay fallback when direct peer-to-peer is not possible
- no dependency on TURN / WebRTC / coturn
- IPv4 and IPv6 on one Linux UDP socket when dual-stack is available

## What this pass does

- listens on one UDP port
- defaults to `::` on Linux and attempts dual-stack IPv6 + IPv4 bind
- lets a host create a room
- lets one guest join that room
- returns each peer's public endpoint to the other peer
- carries IPv4 and IPv6 peer endpoint metadata in `PEER_INFO`
- forwards relay packets between peers when asked
- times out stale clients
- keeps the implementation small and dependency-free

## Current limits

- authentication / access control: not yet
- persistent room registry: not yet
- more than 2 peers per room: not yet
- built-in rate limiting: not yet
- relay traffic accounting: not yet
- TURN / ICE / STUN compatibility: not yet

## Build

```bash
make
```

## Run manually

```bash
./uzenet-relay --bind :: --port 43810 --state-dir /var/lib/uzenet-relay
```

Notes:

- On Linux, binding `::` will usually accept both IPv6 and IPv4 because the server disables `IPV6_V6ONLY`.
- If you want IPv4-only behavior, use `--bind 0.0.0.0`.
- If you want IPv6-only behavior, bind to a specific IPv6 address and let your firewall enforce policy.

Add `--verbose` if you want packet logging.

## Install as a service

```bash
./install-uzenet-relay.sh
```

That script rebuilds the binary, creates the `uzenet-relay` system user, creates `/etc/uzenet-relay` and `/var/lib/uzenet-relay`, installs `/usr/local/bin/uzenet-relay`, and installs and enables a systemd unit.

## Compatibility note

The protocol header remains `version 1`, but `PEER_INFO` now includes extra address-family fields after the original IPv4-compatible prefix.

That means:

- old clients still understand IPv4 peer info
- new clients can use the appended fields for IPv6 peer endpoints
- old clients will not be able to direct-punch an IPv6-only peer until they learn the extended `PEER_INFO` layout


## Public room browsing

This pass adds lightweight public-room discovery over the same UDP relay protocol.
Hosts may mark a room public or private at create time. Public rooms with only a host present are returned by `UZRLT_LIST_REQ`, so clients can browse and auto-join without manually typing the room code. Private rooms remain code-only and are not listed.


## Emulator lobby

The relay also serves the emulator matchmaking lobby used by CUzeboxEX
(**Simple Netplay**, lobby server `uzenet.us` by default) and by the
`uzenet.us/emu_lobby/` page. A lobby match is a public room tagged with the
ROM CRC and the emulator's version; the lobby lists waiting matches by game and
version and refuses joins from another version. See
[PROTOCOL.md](PROTOCOL.md#emulator-lobby).

## WebSocket gateway for browsers

`uzenet-relay-ws.py` (Python 3 standard library only) lets browser pages and
the browser build of CUzeboxEX reach the relay. Each WebSocket connection gets
its own UDP socket to the relay; each binary message is one datagram.

```bash
./uzenet-relay-ws.py --bind 127.0.0.1 --port 43811 --relay-host 127.0.0.1 --relay-port 43810
```

Options: `--max-clients` (256), `--max-per-ip` (8), `--rate` (messages per
second per connection, 400), `--trust-proxy` (take the client address from
`X-Forwarded-For`, for use behind Caddy), `--verbose`.

`install-uzenet-relay.sh` installs it as `/usr/local/bin/uzenet-relay-ws` with
the `uzenet-relay-ws` systemd service, and the Caddyfile written by
`install-uzenet-core.sh` proxies `/emu_lobby/ws` to it.

## Tests

```bash
python3 tests/test_lobby.py -v
```

builds the relay and runs it with the gateway on loopback: lobby ordering,
game and version filters, paging, version-mismatch refusal, a browser guest
joining over WebSocket and relaying data with a UDP host, and the legacy
public-room list.

## Browser play on the lobby page

The lobby page lists matches without anything else installed. To let visitors
play in the browser too, build CUzeboxEX with
`make TSYS=emscripten FLAG_WEB_NETPLAY=1 VER_NAME=<native release name>`, copy
`cuzebox.js` and `cuzebox.wasm` to `uzenet-site/emu_lobby/` on the server and
add `emulator.json` there:

```json
{"script":"cuzebox.js","version":"<native release name>"}
```

Browser players can only play native players of that same version.
