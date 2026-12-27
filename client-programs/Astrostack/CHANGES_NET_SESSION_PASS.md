# Astrostack net session pass

This pass turns the previous raw packet transport into a usable experimental session layer.

## Changes

- Added explicit netplay protocol versioning.
- Expanded `HELLO` packets to carry:
  - protocol version
  - local prelag setting
  - input ring size
  - 16-bit local nonce
- Added `READY` packets.
- Added `START` packets.
- Added deterministic host selection from the exchanged nonces.
- Net rounds no longer start from local START alone.
- Local START now only marks the local side ready.
- Countdown starts only after:
  - link is seen
  - protocol settings match
  - both sides are ready
  - the host sends START
- Remote delayed input now begins from tick zero only after the session starts.
- Local input remains immediate after the synchronized countdown begins.
- Input packets are not sent until the round session has started.
- HELLO and READY are resent periodically while waiting, so a dropped startup packet does not permanently stall the link.
- Added pre-round network status text:
  - `LINK]]` waiting for a peer packet
  - `BADNET` protocol/prelag/ring mismatch
  - `START]` press START to ready
  - `WAIT]]` waiting for remote ready
  - `SYNC]]` both ready, waiting for start
- Added compact net HUD status labels:
  - `LN` no link yet
  - `BD` bad/mismatched protocol
  - `ST` not locally ready
  - `RD` local ready
  - `SY` ready/synchronizing
  - `NT` active netplay
  - `LG` remote input is late beyond the prelag window

## Notes

- This is still behind `NETPLAY_EXPERIMENTAL`.
- This still assumes a byte-stream transport is already connected.
- This does not yet implement reconnect, lobby matchmaking, desync repair, or ESP/Uzenet room discovery.
- Host-side syntax checks pass for both normal builds and `-DNETPLAY_EXPERIMENTAL=1 -DUART=1` builds.
- START is resent briefly by the selected host during the first active frames so a single dropped START packet does not strand the peer.
- HELLO replies are sent only on first link sighting to avoid a HELLO echo storm.
