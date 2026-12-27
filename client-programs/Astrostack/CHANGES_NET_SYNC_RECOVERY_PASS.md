# Astrostack net sync/recovery pass

This pass strengthens the experimental prelag netplay layer without changing offline play.

## Netplay protocol

- Bumped `NETPLAY_PROTOCOL_VERSION` to 2.
- Input packets now use a 16-bit tick.
- Each input packet redundantly carries the current input plus the previous three inputs.
- The remote input ring now stores 16-bit ticks, avoiding the old 8-bit rollover ambiguity.

## Recovery behavior

- Missing remote input no longer permanently strands the remote display as easily; later packets can refill recent gaps.
- Late remote input now raises a recovery flag after `NETPLAY_RECOVERY_LATE_FRAMES`.
- The HUD can show `RC` for recovery mode, `LG` for late remote input, and `PK` for packet checksum/parser errors.

## Garbage attack safety

- Network attack packets now carry cumulative attack total, not just one attack amount.
- Repeated attack packets are therefore idempotent; duplicates do not double-apply garbage.
- Recent attack totals are resent for a short window so one damaged packet is less likely to drop an attack forever.

## Sync/status packets

- Added periodic `SYNC` status packets.
- Sync packets report round id, local tick, local state, a lightweight local well hash, remote-late-frame count, and recovery flag.
- These are diagnostic/status packets for now; they do not rollback or overwrite gameplay state.

## Validation

- Host-side syntax check passes for the normal offline build flags.
- Host-side syntax check passes for `-DNETPLAY_EXPERIMENTAL=1 -DUART=1`.
- A real `.uze` build still needs the AVR toolchain and Uzebox kernel tree.
