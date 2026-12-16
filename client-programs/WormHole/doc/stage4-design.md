# UzeWormhole stage 4 — WebSocket rendezvous and mailbox handshake

Stage 4 connects the Stage-3 PAKE/encrypted-state layer to the current Magic
Wormhole rendezvous protocol while preserving the original architecture:

```text
ATmega644                           ESP8266
-------------------------------    -------------------------------
random/entropy                     Wi-Fi
SPAKE2 / Ed25519                   TLS socket establishment
HKDF / SecretBox                   transparent UART byte transport
WebSocket framing           <----> no Wormhole keys or plaintext
/v1 mailbox state
```

## Rendezvous flow

Allocator:

```text
WebSocket open
  bind(appid, side)
  allocate
<- allocated(nameplate)
  claim(nameplate)
<- claimed(mailbox)
  open(mailbox)
  add(pake)
```

Joiner skips `allocate` and begins with the numeric nameplate extracted from the
entered code. Both peers then follow the same flow. The first message from the
other side triggers `release(nameplate)`. Own-side message echoes are ignored.
The peer `pake` body completes SPAKE2 and causes an encrypted `version` add. A
valid peer `version` authenticates the shared key and changes the session to
`UW_HS_VERIFIED`.

The code tracks one peer side. A different second peer is treated as a protocol
error rather than silently joining a three-party mailbox.

## WebSocket implementation

The ESP receives ordinary TLS bytes; the AVR performs RFC6455 itself. This keeps
ESP firmware stock and makes the transport reusable.

The client implements:

- HTTP/1.1 Upgrade request
- random 16-byte `Sec-WebSocket-Key`
- SHA-1 + Base64 verification of `Sec-WebSocket-Accept`
- required masking of all client frames
- payload lengths through 65535 bytes
- incremental unmasked server parsing
- server fragmentation for data messages
- PING -> PONG and CLOSE response

To avoid another 125-byte AVR buffer, a control frame interleaved *inside* a
fragmented data message is rejected. Normal unfragmented mailbox traffic is not
affected.

## JSON bounds and buffers

The rendezvous parser is deliberately bounded and heap-free:

```text
side             10 bytes
nameplate        15 characters maximum
mailbox          96 characters maximum
phase            23 characters maximum
message body     320 decoded bytes maximum
WebSocket JSON   768 bytes maximum
```

Unknown JSON keys are skipped. Message bodies are hex-decoded while parsing.

The high-level client requires:

```text
UzeWormholeClient             about 0.5 KiB (host sizeof=512; AVR expected lower)
JSON scratch                  768 B
body/application scratch      320 B
```

The JSON receive buffer becomes outgoing JSON scratch only after parsing is
complete. For numeric application records, `app_out` may be the same address as
`body_scratch`; SecretBox authenticates first, then decrypts safely in-place.
The test transcript exercises this aliasing path.

## Compact generated codes

The current desktop code parser does not validate suffix words against the PGP
wordlist. It requires a numeric nameplate and a code with no spaces. Stage 4
therefore allocates two random bytes and prints the tail as:

```text
xx-yy
```

Example:

```text
7-a3-f4
```

This preserves the 16 bits of suffix randomness provided by a standard two-word
code while avoiding the 512-entry word table on AVR. Receiving standard word
codes is unaffected because SPAKE2 consumes the complete code as entered.

## ESP transport and persistent UzeNet settings

The normal UzeNet configuration owns the saved mutual-TLS connection. The
Wormhole utility must temporarily connect to a different public host without
changing that persistent setup.

Stage 4 performs:

```text
+++                         leave transparent mode
AT+CIPSSLCSNI?              remember saved SNI
AT+SYSSTORE=0               following supported settings are RAM-only
AT+CIPRECONNINTV=0
AT+CIPMODE=0
AT+CIPCLOSE
AT+CIPSSLCCONF=0            temporary public relay transport
AT+CIPSSLCSNI="relay.magic-wormhole.io"
AT+CIPSTART="SSL","relay.magic-wormhole.io",443
AT+CIPMODE=1
AT+CIPSEND                   raw TLS/WebSocket bytes
```

On close, Stage 4 leaves transparent mode, closes the temporary socket, restores
the captured SNI and executes `AT+RST`. The flash-backed ESPSETUP settings then
reassert the normal saved link.

`CIPSSLCCONF=0` means the temporary relay TLS connection does not authenticate
the server certificate. Wormhole's PAKE and SecretBox still authenticate and
encrypt the peer data independently of the mailbox. This does not prevent
network-level denial of service or metadata observation. Public-CA provisioning
can be added later without changing the AVR Wormhole protocol.

## AVR flash/RAM status

Large immutable tables and strings are explicitly marked `PROGMEM`. A synthetic
Clang AVR `-Os` compile of the Stage-4 source measured about 42 KiB of `.text`
and 2 KiB of `.progmem` data before a final link. Nearly all ordinary read-only
C data has been eliminated from the probe; four bytes of BSS are the entropy
session serial. This is a planning result only. The supplied `avr/Makefile`
exists specifically so the real Uzebox `avr-gcc` toolchain can provide:

- object section sizes
- `.data` / `.bss` surprises
- per-function `.su` stack estimates
- unresolved platform symbols

SPAKE2/Ed25519 remains the deepest stack path. WebSocket and mailbox parsing do
not create another comparable stack peak.

## Ordering limitation

The rendezvous server may deliver messages out of order. PAKE/version messages
are phase-named and naturally idempotent enough for the current handshake.
Stage 4 accepts a numeric application phase only when it equals the next
expected phase. Stage 5 will add the small reorder mechanism needed by the file
application layer before relying on multiple numeric records.
