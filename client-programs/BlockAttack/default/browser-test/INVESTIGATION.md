# Browser backlog investigation — 2026-10-24

Production ROM: build 2, SHA256
`8b2ed50013d894970522c1fb607b0064feb7017965f5a17246bb0eab1474447e`.

Two fresh headless Edge contexts loaded this ROM and used temporary guests on
uzenet.us. The test substituted an isolated matchmaking ID in the outgoing
control record, avoiding normal game rooms. Both clients ran on the same PC.
`check_browser_live.js` records public protocol headers, not certificate keys.

The first timing run showed median new-batch intervals of 157.6 and 158.6 ms.
Each batch contains eight updates, so a 60 Hz producer requires a sustained
interval no greater than 133.3 ms. The outgoing 128-record queue fills when
delivery stays slower than production. Local controls continue until that
explicit overflow failure; the opponent then receives a session error.

A second run captured loopback UDP headers at the server (74-byte snapshot,
no game-message bodies). `analyze_room_timing.py` filters this capture to the
diagnostic match and correlates incoming messages/ACKs with forwarded packets:

- 375 incoming messages/ACKs, 356 matched forwards.
- Median Room forwarding: 0.071 ms; p99: 0.542 ms; maximum: 0.998 ms.
- Excluding the final 500 ms, 18 packets were not forwarded.
- Seventeen arrived 17.806–19.967 ms after the last accepted packet; one arrived
  after 0.171 ms in a burst.

`custom-firmware/server/un_room.inc:ur_room_oob` rejects arrivals less than
20,000 microseconds after the previous accepted message or ACK. Firmware also
schedules at 20 ms. Network/scheduler jitter compresses arrival spacing and
causes valid traffic to fail this strict check. Reliable retries then add delay.

Python was measured separately, without altering/restarting production services.
`uzenet-browser/profile_packet_loop.py` runs the installed `Bridge.run` and HMAC
gateway on the same VM using synthetic queues. It excludes WAN, authentication,
and periodic account checks; each case lasts five seconds:

| Connections | Packets/s | Median forwarding | p99 | Maximum | Cyclic collections |
|---|---:|---:|---:|---:|---:|
| 2 | 80 | 2.316 ms | 3.039 ms | 5.394 ms | 0 |
| 8 | 800 | 2.463 ms | 2.897 ms | 3.796 ms | 0 |

GC remained enabled. These measurements do not exclude occasional production
GC/CPU pauses, but provide no evidence that GC explains this sustained backlog.
The live packet loss is directly consistent with Room's strict rate check.

Recommended changes, not implemented or deployed by this investigation:

1. Keep a bounded average packet rate but allow a small burst for jitter, instead
   of rejecting every packet just inside the 20 ms boundary.
2. Improve Block Attack's acknowledgment-limited batch throughput, preserving
   immediate local input and exact owner-record replay. Larger/adaptive batches
   or pipelining need testing; increasing queue capacity alone is insufficient.
3. Preserve specific failure codes and add opponent-name display.

Raw browser metadata and summaries are alongside this document. The initial
timing trace is `timing-first.json`; the server-correlated run is `timing.json`.
