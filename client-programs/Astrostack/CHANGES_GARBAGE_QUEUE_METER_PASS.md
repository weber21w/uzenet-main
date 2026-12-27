# Garbage queue / composited meter pass

## Queue correctness

- Added `player_t::garbage_pending` as the authoritative incoming-row queue.
- Attacks now cancel the sender's queued pressure first, then queue any remainder directly on the opponent.
- Applying a garbage row decrements `garbage_pending` immediately.
- `garbage_tx` and `garbage_rx` remain cumulative statistics, but no longer determine whether pressure exists.
- Netplay attack deltas are converted directly into local queued pressure.
- This removes cumulative `tx-rx` drift as a possible cause of both incoming meters remaining full indefinitely.

## Incoming meter graphics

- Removed raw garbage-block pips and the dynamite overflow cap.
- The eight repeating center-background variants are copied into gameplay-only Mode 3 RAM tiles.
- Each RAM tile receives a small mirrored garbage-pressure jewel composited over the original pixels.
- Empty meter cells restore their exact ROM background variant rather than becoming black.
- The left and right indicators hug their respective wells while preserving the continuous center texture.
- Queues above the twelve-line visible range flash the top composite instead of substituting a raw dynamite tile.
- No new ROM tile indices or additional RAM-tile storage were required; the existing 30 Mode 3 RAM tiles are reused after leaving the title screen.

## Validation

`make validate` now checks explicit queue draining, cancellation/reversal, patterned-background restoration, composited RAM meter tiles, and local P1/P2 routing.
