# Astrostack Net Diagnostics Pass

This pass adds a standalone experimental network test screen so the UART/netplay layer can be checked before starting real gameplay.

## Changes

- Bumped experimental netplay protocol to version 5.
- Added `PING` and `PONG` packet types.
- Added packet transmit counter tracking.
- Added ping/pong counters and last received ping sequence tracking.
- Added a `NET TEST` option in the Uzenet submenu when `NETPLAY_EXPERIMENTAL=1`.
- Added a diagnostic screen showing:
  - link seen status
  - protocol compatibility
  - host selection
  - session id
  - packet TX/RX counts
  - bad/checksum packet count
  - ping transmit count
  - pong receive count
  - last pong sequence
- The diagnostic screen sends periodic ping packets and responds to peer pings with pongs.
- The diagnostic screen uses the same HELLO/session negotiation as gameplay, so it tests the real handshake path.
- Exiting the diagnostic screen resets the netplay state cleanly.

## Validation

Host-side syntax checks pass for:

- normal offline build
- `-DNETPLAY_EXPERIMENTAL=1 -DUART=1`

A real `.uze` build still requires the Uzebox AVR toolchain and kernel tree.
