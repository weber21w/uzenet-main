# UzeWormhole stage 1 design

## Boundary

All Magic Wormhole cryptography is intended to execute on the ATmega644.
The ESP8266 is a transport adapter only: TCP/TLS/WebSocket connection setup and
byte transport. No SPAKE2 private scalar, PAKE password, Wormhole session key,
or file plaintext needs to be sent to the ESP specifically for crypto work.

The existing UzeNet saved-link client is included as an integration reference.
It already demonstrates entering/exiting ESP-AT transparent mode without a
custom crypto command.

## Exact SPAKE2 compatibility target

Normal `wormhole send` / `wormhole receive` uses:

- appid: `lothar.com/wormhole/text-or-file-xfer`
- password: the complete invitation code, including numeric nameplate
- `SPAKE2_Symmetric`
- side byte: ASCII `S`
- Ed25519 group
- public PAKE message: 1 side byte + 32-byte compressed point
- password-to-scalar: HKDF-SHA256, salt empty, info `SPAKE2 pw`, 48 output bytes,
  interpreted big-endian and reduced modulo the Ed25519 subgroup order
- symmetric blinding point: arbitrary-element seed `symmetric`
- random scalar: 64 random bytes interpreted big-endian and reduced modulo L
- final transcript: SHA256(password), SHA256(appid), lexicographically sorted
  two 32-byte PAKE points, shared point bytes; SHA256 of their concatenation

`tools/reference_spake2.py` implements this profile without third-party Python
packages and emits a deterministic vector for the future AVR point-math code.
It is a test oracle, not production cryptography.

## Implementation order

1. SHA-256 / HMAC / HKDF (done, host tested)
2. enlarged local hardware entropy pool + conditioner (patch supplied; hardware
   entropy characterization remains)
3. AVR fixed-width field arithmetic modulo 2^255-19
4. Ed25519 point decode/encode/add/double/scalar multiplication and subgroup check
5. SPAKE2 symmetric start/finish against deterministic vector
6. Magic Wormhole mailbox state machine and encrypted `version` phase
7. SecretBox-compatible XSalsa20-Poly1305
8. relay-only Transit and SD streaming
9. optional direct TCP later
