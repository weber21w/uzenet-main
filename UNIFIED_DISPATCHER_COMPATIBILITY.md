# Unified dispatcher compatibility

The July 2026 unified-dispatcher snapshot is useful as a design reference, but
it is not wire-compatible with this repository's UzeSpy stack.

| Area | Current UzeSpy stack | Dispatcher snapshot |
|---|---|---|
| Listener | room TCP/TLS and UDP, shared default 34567 | one TCP listener, default 47370 |
| Framing | legacy password/RSVP followed by `0xF0\|tunnel`, length, payload | 12-byte `UZNT` v1 header plus payload |
| Identity | eight-character room password and eight-byte RSVP token | username, SHA-256 value, 16-byte session token |
| Services | room connection plus Unix-socket sidecars | in-process service IDs 1 Identity, 2 Room, 3 FS |
| Radio | tunnel 1 sidecar | no Radio service |
| ROM catalog | tunnel 2 sidecar | FS is only a placeholder |

Replacing `uzenet-room` with the dispatcher would therefore break login,
tunnel routing, Radio, and the ROM updater. A compatibility gateway or a
coordinated client/server protocol migration would be required.

## Concepts adopted here

- Explicit liveness: UzeSpy sends Radio `Ping` every four seconds without other
  outbound traffic, and ignores `PONG` as UI noise.
- Recovery: UzeSpy retries ESP/WiFi/TCP/RSVP setup after a failed connection.
- Configurability: the existing host, password, and `UN_SSL_PORT` settings now
  drive the real connection path.
- Cross-service testing: the room test target checks the 30-second inactivity
  policy against Radio's `Ping/PONG` contract. Its live smoke test also covers
  the actual deterministic Radio daemon, persistent sidecar transport, a
  latency-bounded 32-result burst, favorite lifecycle, metadata, audio, and
  playback controls. Authenticated room sockets are nonblocking so queued
  one-way tunnel output is not paced by the login read timeout. The root
  `make test` target runs room, Radio, and ROM-service regressions together.

The current room and Radio implementations already serialize their relevant
writes, so the dispatcher snapshot's write-locking principle did not require a
new wire or sidecar abstraction.

## Deferred migration work

A future unified protocol should first define Radio and ROM service IDs,
authentication suitable for an AVR client, TLS, and an adapter period in which
legacy tunnel clients continue to work. The snapshot's unsalted SHA-256 account
format, missing TLS, and placeholder FS service should not be treated as a
production replacement.
