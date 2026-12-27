# Astrostack net TX budget pass

- Bumped experimental netplay protocol to version 12.
- Added a per-frame optional packet budget so diagnostics/sync/resends cannot flood the UART path.
- Gameplay input packets remain critical and are still sent every active netplay frame.
- HELLO/READY/START/ABORT and first attack packets remain critical.
- PING/PONG/SYNC and attack resend packets are now optional and may defer when the frame budget is already used.
- Added runtime tracking for deferred optional packets.
- Added peak per-frame TX byte tracking for diagnostics.
- Added `DF` HUD status when optional packets are being deferred.
- `NET TEST` now shows deferred-packet count and peak per-frame TX bytes.
- Host-side syntax check passes for normal offline build and `-DNETPLAY_EXPERIMENTAL=1 -DUART=1`.
