# Astrostack net-prelag pass

This pass adds the first real netplay architecture layer without changing the normal
single-player or local-versus flow.

## Model

- Local player input remains immediate.
- The remote player is rendered with a fixed prelag delay (`NETPLAY_PRELAG_FRAMES`).
- Remote input is stored in a small tick-indexed ring buffer.
- If remote input is late, the last known remote pad state is held rather than stalling local play.
- Garbage is settled only at the end of a completed chain, after chain-star follow-up is resolved.
- In Uzenet/netplay mode, delayed simulated remote attacks do not hurt the local player.
- Only authoritative remote attack packets can add pending garbage against the local field.
- Local attacks cancel authoritative incoming garbage first, then send the remainder as an attack packet.

## Added code

- `netplay_t` state structure.
- Input packet packing/unpacking.
- Remote input queue API: `NetplayQueueRemoteInput()`.
- Authoritative remote attack API: `NetplayQueueRemoteAttack()`.
- Per-frame local input send hook.
- `CommitGarbageAttack()` abstraction replacing direct garbage send/cancel math.
- HUD label support for netplay remote player.

## Current limitation

The transport parser is still not wired to UART/ESP payloads. The Uzenet menu remains guarded by
`NETPLAY_EXPERIMENTAL`, which defaults to `0`, so the unfinished mode is not accidentally exposed as
finished gameplay.
