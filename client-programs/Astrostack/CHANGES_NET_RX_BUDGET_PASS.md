# Net RX Budget Pass

- Bumped experimental netplay protocol to version 13.
- Added a receive-side byte budget per frame so noisy or bursty UART input cannot monopolize game time.
- Added a per-pump bad-packet limit so malformed streams back off until the next frame.
- Added RX diagnostics counters for deferred RX work, bad-frame hits, and peak RX bytes per frame.
- NET TEST now displays TX/RX peak byte pressure and RX deferrals.
- HUD can show `RB` for receive budget pressure and `BF` for too many bad packets in a frame.
- Kept critical gameplay TX behavior unchanged.
