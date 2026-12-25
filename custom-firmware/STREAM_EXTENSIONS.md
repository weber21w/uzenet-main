# Optional transport extensions

These additions build on the cancellation/CLOSE-fence changes already present
in this workspace. Existing UART-v4 opcodes, reply lengths, authentication,
PA7 timing, baud settings, and the 42-byte `UnMinimal` layout are preserved.
The out-of-band CANCEL/READY exchange still resets tags and clears all modes.
No reconnect grace period, host migration, or automatic game conversion is
implemented by these additions.

## Performance queries: service opcode 39

`PERFORMANCE` with no arguments returns OK and `[version=1, pages=6,
page_bytes=20]`. Argument `[0]` freezes a new sample. Arguments `[1]` through
`[5]` read its other pages. Every page reply adds `[sample_serial_le16,
five_values_le32]` after tag/status, fitting the existing 24-byte payload.
Cached retries return the original page. Read page zero first, then require
the same serial on all pages. There is no background telemetry traffic.

| Page | Five 32-bit values |
| --- | --- |
| 0 | module sample time in ms, session age in ms, encoded UART RX bytes, UART TX bytes admitted to the adapter, output-paused ms |
| 1 | car captures, car records handed to the game, replaced pending records, state UDP packets scheduled, accepted state UDP packets |
| 2 | discarded reordered/duplicate car states, estimated missing timed datagrams, local input cursor advances, independent-input event batches, peak queued UART bytes |
| 3 | OOB control packets, OOB gameplay packets, OOB background packets, next accepted local-input frame, consumed-input cursor |
| 4 | four remote-car ages since module reception in ms (`ffffffff` if unavailable), queued UART bytes in bits 0..7 plus paused flag in bit 8 |
| 5 | four original capture ticks, capture-valid car mask (timed rooms only) |

Argument `[255]` clears these counters and the diagnostic sample, retaining
the separately latched first-failure record and actual gameplay/replay state.
It also resets only the loss-estimator baselines, not network sequence numbers.
Counters are unsigned 32-bit; derive rates from consecutive samples and their
module timestamps, using modular differences. The missing-datagram value is
an estimate/gauge: late arrivals within the 64-packet observation window can
reduce it. It is not a permanent loss count or an end-to-end latency measure.
An already-paused UART interval is included in a frozen sample without being
double-counted later. The native browser bridge measures adapter delivery;
the physical module counts FIFO admission and the local emulator counts byte
delivery to the emulated UART.

## Full-duplex independent inputs: service opcode 40

`INPUT_STREAM` with no arguments returns `[version=1, max_batch=8,
max_payload=24]`. `[1]` enables the mode; `[0]` disables it. Repeated enable is
idempotent. It supports running profiles 6/7 with zero delay, zero rollback
window, and at least one remote seat. It does not run game logic, fabricate
missing samples, or silently turn a rollback game into an independent one.
Existing INPUT_SEND/READ and BURST remain available when this mode is off.

Upload UART type `32` hex has this payload:

```
consumed_remote_next_le32, first_local_frame_le32, count8, local_samples...
```

Samples contain locally owned seats in ascending order, each using the
negotiated input width. `count` is 0..8 and the entire payload must fit 24
bytes, so wider/multilocal games use smaller batches. A zero count sends only
the receipt cursor. Accepted local input frames are consecutive and immutable.
Repeated retained samples must match. Old samples outside the retained window
are ignored. All duplicate checks precede any input commit.

Download UART type `b3` hex has:

```
status8, accepted_local_next_le32, first_remote_frame_le32, count8, remote_samples...
```

Remote samples contain only remote seats, in ascending order. The batch stops
at the first incomplete frame and never exceeds the UART payload budget.
Status `80` hex means OK; bit zero additionally asks the client to retry from
the accepted watermark because an upload has a gap or the window is full.
An error is instead `[10 hex, reason8]`, which disables this streaming mode.

Uploads do not consume reliable tags or wait for a command reply. The module
reports the accepted watermark asynchronously. The game retains inputs until
accepted and can include recent samples in later uploads. Downloads remain
retained until the game reports `consumed_remote_next`: sending a UART frame
is not proof the game received or simulated it. Unconsumed downloads can repeat
after 100 ms; an otherwise idle stream sends a one-second heartbeat. A full
upload window still accepts a valid consumption cursor so it cannot deadlock
its own credit recovery. The existing 64-frame authenticated network recovery
window remains bounded and is never overwritten to keep a game moving.

Disable before changing protocols or resuming tagged INPUT_SEND/READ. Those
operations are rejected while duplex input is active. Reliable control and
CANCEL remain independent and retain their existing tags/cache/close fence.

## Capture timestamps: service opcode 41 and snapshot mode 2

`CAPTURE_TIME` returns `[version=1, tick_bits=32, records_per_frame=1,
snapshot_stream_mode=2]`. Timestamped snapshot participants explicitly set
START match-option bytes 12..15 to `[84,83,1,0]` (`T`, `S`, version 1, zero).
The Room already matches these options, isolating timed rooms from existing
RCF1 rooms. Only `RCF1SNP2` snapshot lobbies use this codec.

Enable with SNAPSHOT_STREAM (38), argument `[2]`. Existing argument `[1]` and
the existing two-car compact format remain unchanged for ordinary rooms.
Untagged upload type `33` hex contains:

```
epoch_le16, source_capture_tick_le32, compact_car_record[11]
```

Download type `b4` hex contains:

```
epoch_le16, source_capture_tick_le32, local_queue_age_ms_le16, compact_car_record[11]
```

The original game tick travels through direct or relayed authenticated UDP.
Its units are chosen by the game, not synchronized wall time; compare source
ticks modulo 32 bits. Queue age is time since the receiving module accepted
the state, saturating at 65535 ms. It excludes unknown network transit time.
Heartbeats carry just the epoch; errors carry epoch plus reason and disable
the mode. Invalid owners, stale epochs, duplicate/backwards capture ticks,
malformed records and nonzero reserved padding cannot replace current state.

Timed UDP still uses authenticated OOB lane 2 and the unchanged 72-byte outer
packet. Payload byte 1 is 19: bytes 8..11 are capture tick32, bytes 12..22 the
compact record, and bytes 23..26 a per-destination stream sequence32. Bytes
27..31 remain zero. This sequence supports meaningful per-peer gap/reordering
estimation without confusing CPU rotation or other peers' packets with loss.
Ordinary rooms keep byte-1 lengths 11/22. Timed rooms permit at most one packet
per peer per 4 ms; ordinary rooms retain 8 ms. Both use the same aggregate
one-OOB-packet/ms ceiling. The existing Room forwards the authenticated payload
without a server protocol change.

One timed car fits each UART frame rather than two. Games choose timestamps
explicitly, accepting that framing overhead; current RCF1 ROMs do not pay it.

## Traffic priorities

The OOB scheduler prioritizes game configuration/join data and urgent service
messages, then fresh state, then names/chat and background consumption ACKs.
Pending background traffic receives a fair slot after at most seven selected
foreground OOB packets. Reliable-message backoff and the aggregate ceiling
are retained. The physical worker no longer requires an idle gap after every
input packet before considering OOB; that requirement could starve control
and positions during a sustained input stream. PA7 can pause game-facing
output without stopping network service or incoming state/input uploads.

## AVR clients

New input/timed clients build their C client and AVR assembly with
`-DUN_MINIMAL_STREAM_EXTENSIONS=1`, then include `client/un_stream.h`.
The flag defaults off so existing builds omit these additional receive paths.
`um_datagram()` incrementally encodes type/payload/CRC from the same existing
26-byte scratch. The helpers prepare input/timed uploads and expose borrowed
views of validated events. They allocate no persistent storage. Event pointers
expire on the next received byte. Caller-owned cursors, input retention and
game simulation remain the game's responsibility. Do not acknowledge remote
consumption until those samples have actually been applied/stored by the game.

## Zero-round-trip v6 stream opcodes (`0x34..0x37`, `0xB5..0xBA`)

Building on the same `um_datagram()` / `UN_MINIMAL_STREAM_EXTENSIONS=1` path
(with zero increase to the 42-byte `UnMinimal` struct):

- **Slim 8-bit input stream (`UN_INPUT_SLIM_WRITE 0x36` / `UN_INPUT_SLIM_FRAME 0xB7`)**:
  Enabled via `UE_START` 22nd arg `UE_START_OPT_INPUT_SLIM` (`0x08`) or
  `UE_INPUT_STREAM(2)`. Replaces the 9-byte/10-byte 32-bit header with 2-byte
  uplink (`consumed_lo, first_lo`) and 3-byte downlink (`flags, next_lo, base_lo`)
  headers, reconstructing exact 32-bit cursors via signed 8-bit deltas (exact
  for `UR_WINDOW < 128`). `flags` also carries live P2P status
  (`UN_SLIM_FLAG_DIRECT = 0x02`) and 2-bit link quality (`UN_SLIM_LQ(flags) = 0..3`).
  Supports read-only live spectators (`local_seats = 0`, 2-byte consumption ACK).
  Cuts 60 Hz UART wire traffic by ~55%.
- **Zero-RT `US_AUTO_DELAY`**: When combined with `INPUT_STREAM` or `INPUT_SLIM`,
  `UE_START` appends the negotiated `delay` byte directly onto its `UE_OK` reply.
- **2-frame wide redundancy (`width = 3..4`)**: `UR_PROFILE_REDUNDANT` carries
  2 frames (32 B) for 3–4 byte input widths (4 frames for 1–2 byte widths).
- **Drop-in client**: `client/un_easy.h` wraps the full v6 + spectator lifecycle.
- **Push voice (`UN_VOICE_WRITE 0x34` / `UN_VOICE_FRAME 0xB5`)**:
  Enabled via `UE_START_OPT_VOICE_STREAM` (`0x02`). Fire-and-forget uplink
  ADPCM piggybacked on UV3 UDP; downlink pushed only while remote voice is
  active plus one 2-byte silence-end frame (0 Hz idle polling).
- **Fire-and-forget checks (`UN_CHECK_WRITE 0x35`)**:
  8-byte `[frame_le32, hash_le32]` submitted directly into `us_check()` with
  zero UART reply.
- **One-shot names (`UN_NAME_FRAME 0xB6`)**, **status push (`UN_STATUS_FRAME 0xB8`)**,
  **streaming drop-in join (`UN_JOIN_WRITE 0x37` / `UN_JOIN_FRAME 0xB9`)**, and
  **OOB push (`UN_OOB_FRAME 0xBA`)**:
  All opt-in via `UE_START` `p[21]` bits (`0x04`, `0x10`, `0x20`, `0x40`, plus
  `0x80` to collapse `UE_NAME_FORMAT(UE_UPPERCASE, ' ')`). See
  [PROTOCOL_V4.md](PROTOCOL_V4.md) and [FIRMWARE_ARCHITECTURE.md](FIRMWARE_ARCHITECTURE.md).
