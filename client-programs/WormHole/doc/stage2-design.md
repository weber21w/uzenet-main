# UzeWormhole stage 2 — AVR SPAKE2/Ed25519

Stage 2 moves the actual Magic-Wormhole PAKE onto the ATmega644. The ESP8266
still has no PAKE password, private scalar or derived Wormhole key.

## Implemented

- field arithmetic modulo `2^255-19` using 16 radix-2^16 limbs
- AVR-oriented multiplication using only 16x16 -> 32-bit products; no 64-bit
  multiply is needed in the Ed25519 field core
- Edwards point add/double/scalar multiplication
- compressed-point encode/decode
- strict canonical decode, identity rejection, and prime-order subgroup check
- scalar reduction modulo Ed25519 `L`
- fixed base point and Magic-Wormhole symmetric SPAKE point `S` held in flash
- Magic-Wormhole `SPAKE2_Symmetric` start/finish
- transcript derivation matching python-spake2

The fixed deterministic vector in `tests/spake2-vector.json` is reproduced
byte-for-byte. `tools/crosscheck_c_spake2.py` additionally checks 50 generated
cases against the independent Python reference.

## SRAM strategy

The first correct implementation used 32-bit stored field limbs. That made the
nested decode/subgroup path too close to the 4 KiB SRAM ceiling. Stage 2 stores
field limbs as 16-bit values and widens only temporary add/sub values. An
Edwards point is therefore 128 bytes instead of 256 bytes.

A freestanding Clang AVR code-generation probe (`--target=avr -mmcu=atmega644
-Os`) measured the core object code at approximately:

- `uw_ed25519.o`: 5932 bytes
- `uw_spake2.o`: 1204 bytes
- `uw_sha256.o`: 3168 bytes
- `uw_hkdf.o`: 834 bytes
- total: 11138 bytes before final link garbage collection

That probe used synthetic libc/PROGMEM headers solely to exercise the AVR code
generator, so it is not a substitute for the supplied real `avr-gcc` probe.
Run `make -C avr` on the normal Uzebox development machine for authoritative
object and `.su` stack figures.

The same AVR/Clang probe reported the largest individual frames as roughly
493 bytes (`uw_ed25519_scalarmult`), 479 bytes (`uw_spake2_finish`), and 338
bytes (`uw_ed25519_decode`). Following the actual deepest call chain gives an
estimated peak around 1.55 KiB before interrupt/caller overhead. Real avr-gcc
results remain the release criterion.

## Entropy correction

The kernel hardware collector runs once at startup. Therefore repeatedly
calling `GetTrueRandomSeed()` or re-reading the startup pool does not create new
entropy. Stage 2 keeps the 32-byte local startup pool but the conditioner now
mixes a monotonically increasing per-boot session serial into each stream key,
so two SPAKE sessions during one boot cannot replay the same scalar stream.
Across boots, uniqueness/security still relies on the watchdog-RC/Timer1 pool
changing as intended. Physical entropy characterization is required before a
security release.

## Next layer

The next protocol work is the mailbox state machine and encrypted Wormhole
`version` phase, plus XSalsa20-Poly1305/SecretBox. After that, relay-only Transit
can stream authenticated records directly between UART and SD.
