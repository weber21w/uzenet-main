# Net prelag menu pass

- Bumped experimental netplay protocol to version 8.
- Added a runtime Uzenet prelag setting instead of using only the compile-time default.
- Uzenet menu now exposes PRELAG and supports LEFT/RIGHT/START adjustment.
- Allowed prelag values are 4, 6, 8, 10, and 12 frames.
- HELLO negotiation now sends the selected prelag value.
- Netplay protocol compatibility now requires both peers to select the same prelag.
- Remote input delay, mirror hash delay, late-input detection, and recovery thresholds now use the selected prelag.
- Quality gating now uses a dynamic RTT budget derived from the selected prelag.
- NET TEST now shows selected prelag and a recommended prelag estimate from measured RTT.
- Makefile test options now document NETPLAY_DEFAULT_PRELAG_FRAMES.
- Host-side syntax check passes for normal offline build and NETPLAY_EXPERIMENTAL=1 + UART=1 build.
