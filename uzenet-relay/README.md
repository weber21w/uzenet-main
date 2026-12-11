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

`--max-rooms-per-ip N` limits the rooms one IP address may host at once
(default 4, `0` for no limit), so one client cannot fill the lobby.
`--gateway ADDR` (repeatable) exempts the address of a WebSocket gateway,
which carries many browsers from one address; the installed service passes
`--gateway 127.0.0.1 --gateway ::1`. Set the limit with
`UZENET_RELAY_MAX_ROOMS_PER_IP` in `/etc/uzenet-relay/uzenet-relay.conf`.

The relay also carries the emulator lobby's chat: one public channel, kept in
memory only (the last 64 messages, for an hour at most) and never logged.
Each sender may post 4 messages at once and then one every 3 seconds, and the
whole relay at most 60 a minute. When a public lobby match opens, the relay
announces it there ("Lee is hosting Megatris - best of 3 - room ABC123"), at
most once a minute per host. `--no-chat` turns chat and announcements off.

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
ROM CRC and the emulator's version, with an optional short note from the host;
the lobby lists waiting matches by game and version and refuses joins from
another version. See [PROTOCOL.md](PROTOCOL.md#emulator-lobby).

The page also shows how many players are waiting and playing on each version,
gives every match an invite link (`/emu_lobby/?code=ROOMCODE`) that opens the
page with that match picked, and lets signed-in visitors take the game from
the site's game library (`/api/roms`, as on `/try/`).

## WebSocket gateway for browsers

`uzenet-relay-ws.py` (Python 3 standard library only) lets browser pages and
the browser build of CUzeboxEX reach the relay. Each WebSocket connection gets
its own UDP socket to the relay; each binary message is one datagram.

```bash
./uzenet-relay-ws.py --bind 127.0.0.1 --port 43811 --relay-host 127.0.0.1 --relay-port 43810
```

Options: `--max-clients` (256), `--max-per-ip` (8), `--rate` (messages per
second per connection, 400), `--trust-proxy` (take the client address from
`X-Forwarded-For`, for use behind Caddy), `--allowed-origin ORIGIN`
(repeatable), `--any-origin`, `--verbose`.

Only pages from the gateway's own site may connect: a browser's `Origin` must
match the `Host` it sent the request to (Caddy passes it on), so other
websites cannot use the relay through it. Allow more sites with
`--allowed-origin https://example.org` or
`UZENET_RELAY_WS_ORIGINS=https://a.example,https://b.example` in the config.

`install-uzenet-relay.sh` installs it as `/usr/local/bin/uzenet-relay-ws` with
the `uzenet-relay-ws` systemd service, and the Caddyfile written by
`install-uzenet-core.sh` proxies `/emu_lobby/ws` to it.

## Tests

```bash
python3 tests/test_lobby.py -v
```

builds the relay and runs it with the gateway on loopback: lobby ordering,
game and version filters, paging, notes, version-mismatch refusal, the
per-address room limit, the gateway's site check, a browser guest joining
over WebSocket and relaying data with a UDP host, and the legacy public-room
list.

```bash
node tests/test_browser_match.js --chrome /path/to/chrome-headless-shell \
  --build /path/to/cuzebox-ex/_obj_/emscripten --native /path/to/cuzebox --rom GAME.uze
```

plays a whole match end to end: a headless native CUzeboxEX hosts, a headless
Chrome opens the match's invite link on the lobby page, joins with the browser
build and plays. It reports frames per second on both sides (netplay runs in
lockstep, so the native side runs only as fast as the browser keeps up) and
fails below `--min-fps` (55). It needs Node 22 or later and no npm packages.
Build both emulators with the same `VER_NAME`. Playwright's
`chrome-headless-shell` works, as does a normal Chrome or Chromium.

## Browser play on the lobby page

The lobby page lists matches without anything else installed. To let visitors
play in the browser too, install the browser emulator of the CUzeboxEX
release most players use:

```bash
uzenet-site/emu_lobby/install-browser-emulator.sh --tag v2026.12.10
```

Each CUzeboxEX release publishes `CUEX-<tag>-emu-lobby-web.zip`, built with
that release's version name; the script downloads it, checks its SHA-256 and
installs `cuzebox.js`, `cuzebox.wasm` and `emulator.json` next to the page.
It also takes a downloaded zip instead of `--tag`. Browser players can only
play native players of that same version, so run it again after each
release.

To build one yourself instead:
`make TSYS=emscripten FLAG_WEB_NETPLAY=1 VER_NAME=<native release name>`, copy
`cuzebox.js` and `cuzebox.wasm` to `uzenet-site/emu_lobby/` and add
`emulator.json`: `{"script":"cuzebox.js","version":"<native release name>"}`.
