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
