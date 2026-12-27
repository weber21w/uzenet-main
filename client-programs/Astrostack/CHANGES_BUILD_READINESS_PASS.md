# Build Readiness / RAM Hardening Pass

- Default offline builds now keep netplay buffers in tiny stub mode unless `NETPLAY_EXPERIMENTAL=1` is enabled.
- Normal build netplay buffer footprint is reduced from the full experimental allocation to single-entry stubs.
- Full netplay buffers are still enabled automatically for `make NETPLAY=1`.
- Added compile-time power-of-two checks for the netplay ring/history sizes because the runtime uses bitmask wrapping.
- Replaced the old commented experimental Makefile line with a real build option:

```sh
make NETPLAY=1
```

- The default `make` target remains the lean offline/single-player/local-versus build.
- Host-side syntax checks pass for both normal and experimental UART/netplay builds.

Host-side size probe of `netplay_t` using the syntax-check stubs:

- normal build: 110 bytes
- `NETPLAY_EXPERIMENTAL=1`: 434 bytes

This is not a substitute for `avr-size`; it is only a useful RAM-risk check for the game-side netplay state structure.
