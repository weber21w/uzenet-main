# Build 6: spectrum and expanded SPI RAM

Published UZRADIO1 build 6. ROM SHA-256:
`0ce1fb19fcb6ac80f09502b0cf213a608cc16a2d9165f97d8df154e793e38257`.
59,716 flash bytes; 3,657 static SRAM bytes; 439 bytes linked headroom.
Physical hardware has not been tested in this change.

Host client tests passed, including codec, startup/recovery, identity, server
contract, and dynamic ring boundary checks at 128/256/512 KiB and 1/2/4 MiB.
Server tests passed, including spectrum silence and tone-bin checks, all rate
caps, legacy/new feature negotiation, expanded-capacity quality adaptation,
session/worker limits, preferences, playlists, and station health. Two existing
test build lists needed the audit native object added to link successfully.

Edge browser tests against the deployed server:
- 128 KiB detected; 75 seconds of observations, ramp through 1/2/3/4 bits,
  then 4-bit with 60 Hz spectrum and roughly 48 KB PCM buffered. No underruns,
  packet drops, or local reconnects. Spectrum ring wrapped repeatedly.
- 4 MiB detected; 75 seconds of observations with 4-bit / 60 Hz and roughly
  47–48 KB buffered. No underruns, packet drops, or local reconnects.
- Tools control exercised 30 / 15 / Off / 60 limits.
- Injected low-buffer reports exercised actual server quality backoff to
  2-bit / 15 Hz, then 1-bit / Off.
- Forced WebSocket close recovered through a fresh connection and bootstrap.

Spectrum queue occupancy at 60 Hz was approximately 180–185 records, matching
the roughly three-second PCM reserve. The 16-column/two-row display was visually
checked. Startup threshold remains 48,096 samples at both RAM sizes.

Evidence under `build/radio-spectrum/`: `test-128k.log`,
`test-4m-corrected.log` (playback passed; an automated key-release timing issue
was corrected in the separate control test), `test-controls-final.log`, and
`live-4bit.png`. RAM configuration must be set before switching into the Radio
profile; reloading the same profile does not reread its configuration file.

Production deployment used a hash precondition against the previous server,
preserved build 5 protocol support, and restarted Radio in 0.75 seconds. The
browser emulator binary did not require an update. The exact source package is
`/home/ubuntu/releases/radio-spectrum-20261024/source.tar.gz` on the host.
