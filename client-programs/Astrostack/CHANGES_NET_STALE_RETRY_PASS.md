# Astrostack net stale/retry pass

Changes in this pass:

- Bumped experimental netplay protocol to version 4.
- Added a per-handshake `session_id` derived from both peer nonces, round id, and protocol version.
- Tagged gameplay packets with `session_id` so stale packets from a previous failed/retried round are ignored:
  - INPUT
  - ATTACK
  - SYNC
  - READY
  - START
- Removed acceptance of older untagged input/attack packets in protocol 4.
- Fixed a serious START resend issue: duplicate START packets no longer reset the peer's already-started round.
- Added explicit ABORT packets for fatal net/desync errors.
- Fatal desync now repeatedly informs the peer instead of only stopping locally.
- Fatal net error screen now offers:
  - START = retry the current round/match state
  - B = return to title
- Netplay tick processing stops input/sync sends once fatal error mode is entered.
- Added `ID` net status while the link is seen but the session id has not been derived yet.
- Host-side syntax check passes for normal and `NETPLAY_EXPERIMENTAL=1 UART=1` builds.

Notes:

- This is still an experimental transport/session layer. It gives the game much better protection against stale packets and bad restarts, but it still needs real UART/ESP testing on hardware.
