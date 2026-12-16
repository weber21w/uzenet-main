# Stage-5 design notes

## Connection lifecycle

UzeWormhole deliberately uses ESP transparent single-connection mode:

```text
saved UzeNet link @ 9600
        |
        +-- prove link
        +-- UART_CUR -> 115200
        +-- temporary public TLS -> RFC6455 mailbox
        |       SPAKE2 / version / transit hints / file offer+ack
        +-- close mailbox, UART_CUR -> 9600, reset
        |
        +-- prove saved link again
        +-- UART_CUR -> 115200
        +-- temporary plain TCP -> Transit relay:4001
        |       relay-v1 / encrypted 512-byte records / SHA ack
        +-- UART_CUR -> 9600, reset
```

The file-transfer protocol permits the application to close the Wormhole as soon
as it has enough information to start Transit. This avoids CIPMUX=1 and avoids
requiring simultaneous TCP sockets on the ESP8266.

## WebSocket compatibility note

The protocol documentation describes mailbox JSON as binary WebSocket payloads,
but the current Python client uses text frames (`sendMessage(payload, False)`) and
asserts that incoming messages are not binary. Stage 5 follows the current
Python wire behavior for interoperability.

## Transit compatibility note

Current Python Magic Wormhole represents the monotonically increasing Transit
record nonce as a 192-bit **big-endian** integer. Some older prose describes a
different byte order. Stage 5 follows current Python and has independent
libsodium/Python cross-checks.

The AVR stores only a 32-bit record count and places it in the low 32 bits of the
24-byte big-endian nonce. At 512 bytes per record, wrap would require roughly
2 TiB in one direction and is irrelevant to the platform.

## Record layout

```text
4 bytes    encrypted packet length, big-endian
24 bytes   nonce
16 bytes   Poly1305 authenticator
0..512     XSalsa20 ciphertext
```

Maximum frame: 556 bytes.

The same 556-byte allocation is both the input and output workspace:

```text
frame[44..] <- file read
seal(frame+44 -> frame+44)
UART <- frame[0..]

UART -> frame[0..]
open(frame -> frame+44)
file write <- frame[44..]
```

## File control ordering

Mailbox numeric application messages can arrive out of order. Stage 5 does not
allocate a payload reorder queue. Instead it parses the two small semantic
objects independently:

- peer Transit relay hint
- peer file offer or file_ack

The sender becomes ready after both `peer transit` and `file_ack` are present.
The receiver becomes ready after both `peer transit` and `offer` are present and
its own transit hint + file_ack have been emitted.

This is sufficient for the current two-message file-transfer negotiation while
keeping SRAM bounded.

## ESP state ownership

ESPSETUP owns persistent configuration. UzeWormhole changes only current/runtime
state under `AT+SYSSTORE=0`:

- UART_CUR -> 115200 while active
- reconnect disabled while taking over a public socket
- public SSL policy/SNI for rendezvous only
- TCP Transit connection

Before reset the local AVR UART and ESP UART_CUR are returned to 9600. UART_DEF
is never written by UzeWormhole.

## Remaining optimization target

The 60-KiB ROM ceiling, not CPU feasibility, is now the dominant implementation
constraint. WebSocket SHA-1, Ed25519/SPAKE2 and SecretBox are individually
working; further savings should focus on shared parsing/building helpers,
compile-time removal of diagnostics/generic APIs, and kernel flags rather than
moving cryptography to the ESP.
