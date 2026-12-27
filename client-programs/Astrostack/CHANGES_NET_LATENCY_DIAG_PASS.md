# Astrostack net latency diagnostics pass

Changes:
- Bumped experimental netplay protocol to version 6.
- Expanded diagnostic PING/PONG packets to include a sender frame stamp.
- NET TEST now measures frame-based round-trip time from echoed PONG packets.
- Added diagnostic counters/state:
  - last RTT
  - best RTT
  - worst RTT
  - smoothed average RTT
  - outstanding ping count
  - missed/timeout ping count
- Added periodic diagnostic pumping so NET TEST keeps the HELLO/link negotiation alive while measuring pings.
- NET TEST now displays RTT and missed ping count.
- Existing gameplay packet/session behavior is unchanged.
- Host-side syntax check passes for both normal and NETPLAY_EXPERIMENTAL/UART builds.
