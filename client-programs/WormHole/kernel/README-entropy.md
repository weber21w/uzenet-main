# UzeWormhole startup entropy pool

Uzebox's existing `GetTrueRandomSeed()` is a good starting point, but it is a
single 16-bit value generated once during kernel initialization. Repeated calls
return the same two bytes. The existing generator samples phase jitter between
the watchdog's independent RC oscillator and Timer1.

`true_random_pool.patch` generalizes that existing mechanism rather than moving
random generation to the ESP8266.

For UzeWormhole, add to the ROM's kernel options:

```
-DTRUE_RANDOM_GEN=1 -DTRUE_RANDOM_GEN_BYTES=32
```

The patch preserves the stock two-byte behavior unless `TRUE_RANDOM_GEN_BYTES`
is explicitly changed. It keeps the stock sampling density of four watchdog
samples XORed into each output byte, so a 32-byte pool uses 128 watchdog events.

The 32 bytes are then conditioned by SHA-256 and used as the key of the small
HMAC-SHA256 stream in `src/uw_entropy.c`. python-spake2 requests 64 bytes to
choose an Ed25519 scalar; `uw_entropy_read(..., 64)` supplies that interface.

## Security gate

Do not describe the AVR port as cryptographically ready merely because the
code works. Before release, capture many startup pools from physical Uzebox
hardware across temperature/supply/power-cycle conditions and estimate the
minimum entropy. The conditioner removes bias; it cannot create entropy that
was not present in the WDT-vs-Timer1 measurements.
