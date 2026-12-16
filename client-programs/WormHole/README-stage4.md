# UzeWormhole — Stage 4

Standard-compatible Magic Wormhole work for Uzebox/ATmega644. The design still
keeps **all Wormhole cryptography and plaintext on the AVR**. The ESP8266 is
used only to establish the public TLS socket and carry RFC6455 WebSocket bytes.

Stage 4 adds the real rendezvous/mailbox layer above Stage 3. The remaining
major file-transfer work is Transit plus the application file protocol/SD I/O.

## Included

- SHA-256, HMAC-SHA256 and HKDF-SHA256
- 32-byte local startup entropy-pool patch and conditioned per-session stream
- AVR-oriented Ed25519 and Magic-Wormhole `SPAKE2_Symmetric`
- XSalsa20-Poly1305 / SecretBox
- exact Wormhole phase-key and verifier derivation
- SHA-1 + Base64 required by RFC6455 HTTP Upgrade
- masked WebSocket client frames and incremental server-frame parsing
- current Magic-Wormhole `/v1` rendezvous JSON parser/builders
- `bind`, `allocate`, `claim`, `open`, `add`, `release`, `close`, `ping`
- complete allocate and join mailbox handshake state machines
- automatic PAKE after mailbox open
- release of the nameplate after the first peer message
- encrypted `version` verification and numeric application phases
- ESP-AT temporary public-SSL transport that preserves the saved UzeNet setup
- high-level `UzeWormholeClientStartAllocate/StartJoin/Poll/Send/Close` wrapper
- AVR PROGMEM treatment for large constants and protocol strings
- deterministic transcript, crypto, WebSocket and ESP command-sequence tests

## Host tests

```sh
make test
python3 tools/crosscheck_c_spake2.py
python3 tools/crosscheck_secretbox_libsodium.py
```

Expected results include:

```text
PASS: AVR-oriented Ed25519 + Magic-Wormhole SPAKE2 vectors
PASS: XSalsa20-Poly1305 SecretBox matches libsodium vector
PASS: Magic-Wormhole PAKE/version/key-confirmation state vectors
PASS: RFC6455 SHA1/upgrade/masking/incremental frame parser
PASS: Magic-Wormhole /v1 JSON command builders and response parser
PASS: allocate/join mailbox transcript through PAKE, VERSION verification, app phase and close
PASS: ESP-AT saved-link preservation + public SSL + RFC6455 transport mock
PASS: 50 deterministic C/Python SPAKE2 interoperability vectors
PASS: 50 C/libsodium XSalsa20-Poly1305 interoperability vectors
```

The C suite was also run with AddressSanitizer + UBSan and `-Werror`.

## Real AVR size/stack check

On a machine with `avr-gcc`, `avr-libc`, `avr-size` and `avr-nm`:

```sh
make -C avr clean all
```

The Stage-4 probe now compiles the complete crypto, WebSocket, rendezvous,
mailbox-handshake and ESP transport/client object set. A freestanding Clang AVR
code-generation check for ATmega644 at `-Os` measured roughly **42 KiB of text**
plus about **2 KiB of explicitly-PROGMEM constants** before final link garbage
collection. Static writable storage in those objects was four bytes; the real
`avr-gcc` report remains authoritative.

The high-level client is designed around one 768-byte JSON buffer and one
320-byte mailbox body/application buffer. `app_out` may alias `body_scratch`,
which is covered by the transcript test. Together with the client/session state,
the long-lived Stage-4 working set is roughly 1.5 KiB before the Uzebox kernel,
UI and call stack. SPAKE2/Ed25519 remains the stack peak and must be measured
with the supplied `.su` probe on the real toolchain.

## Uzebox entropy option

Apply `kernel/true_random_pool.patch`, then add:

```make
KERNEL_OPTIONS += -DTRUE_RANDOM_GEN=1 -DTRUE_RANDOM_GEN_BYTES=32
```

`GetTrueRandomSeed()` stays source-compatible and `GetTrueRandomByte(index)`
exposes the larger startup pool. Hardware characterization of the watchdog-RC /
Timer1 entropy source remains a release requirement.

## ESP/UzeNet behavior

`uzenet_wormhole_transport.c` starts from the ESPSETUP-owned saved UzeNet link.
It enters AT command mode, captures the current SNI, sets `AT+SYSSTORE=0`,
disables reconnect only for the live session, closes the saved socket, then
opens `relay.magic-wormhole.io:443` and enters transparent mode. On exit it
closes the temporary socket, restores the captured SNI and resets the ESP so the
persistent SAVETRANSLINK settings take ownership again.

The temporary public relay connection currently uses `AT+CIPSSLCCONF=0`, because
the provisioned UzeNet CA slots are not a public WebPKI trust store. The mailbox
is already untrusted in the Wormhole security model: PAKE + SecretBox remain
end-to-end on AVR. An active network attacker can still deny service or observe
traffic metadata. A later hardening option is to provision the public relay CA
and enable ESP server-certificate verification.

## Code format

A receiver accepts normal desktop codes such as `7-purple-sausage`. An Uzebox
allocator currently emits a compact code such as `7-a3-f4`: the numeric
nameplate plus two random bytes rendered as hex. The current desktop client only
requires a numeric nameplate and a no-space code tail, so this is compatible and
keeps the same 16 bits of tail entropy as the normal two-word suffix without a
512-word table in AVR flash.

## Current validation limit

This environment cannot resolve the public relay host and has no Uzebox/ESP
hardware attached, so Stage 4 has not yet completed a live Internet handshake.
The protocol is covered by deterministic two-peer mailbox transcripts and the
ESP/WebSocket path by a command/byte-stream mock. The next hardware milestone is
therefore a real desktop `wormhole` <-> Uzebox PAKE + VERSION handshake.

## Next

Implement relay-only Transit and the `text-or-file-xfer` application protocol,
then stream file contents between Transit and SD without placing whole files in
SRAM. Direct peer-to-peer Transit can remain optional.

See `doc/stage4-design.md` and `doc/stage4-integration.md`.
