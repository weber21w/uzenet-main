# Net Transport Pass

This pass wires the previous prelag netplay model to a small binary packet layer.

## Changed

- `NETPLAY_EXPERIMENTAL` can now be overridden from the Makefile instead of being hardcoded on/off.
- Added a compact binary packet frame:
  - magic byte: `0x5A`
  - message type
  - payload length
  - payload bytes
  - XOR checksum over type, length, and payload
- Added packet parser state to `netplay_t`.
- Added UART-backed send/read helpers guarded by `UART` so normal offline builds remain safe.
- Added receive pumping from `VsyncHook()` before remote input is sampled.
- Added transport-facing packet handlers:
  - `NETPLAY_MSG_HELLO`
  - `NETPLAY_MSG_INPUT`
  - `NETPLAY_MSG_ATTACK`
  - reserved `NETPLAY_MSG_SYNC`
- Local input packets are now emitted through `NetplaySendPacket()`.
- Garbage attack packets are now emitted through `NetplaySendPacket()`.
- Remote input and remote attack packets now feed the existing prelag queues.
- Remote HUD now shows:
  - `WT` before any packet is seen
  - `NET` when packets are flowing
  - `LG` when remote input is late beyond the configured prelag window
- Makefile now includes a commented experimental netplay build line using larger UART buffers.

## Packet payloads

```text
HELLO:  [prelag_frames, input_ring_size]
INPUT:  [tick, packed_buttons]
ATTACK: [settle_id_lo, settle_id_hi, amount_lo, amount_hi]
SYNC:   reserved for later desync-repair work
```

## Still TODO

- Wire this binary stream to the real Uzenet room/tunnel protocol.
- Add match-start/role negotiation so both peers agree who starts and what seed/prelag to use.
- Add periodic sync/checksum repair.
- Add disconnect/timeout UI.
