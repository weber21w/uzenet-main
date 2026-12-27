# Astrostack observed-sequence pass

## Falling pairs

- Removed the synthetic two-of-each eight-block shuffle bag.
- Restored the original 128-entry `spawn_pile` recorded from Kirby's Star Stacker.
- The table contains exactly 32 red, 32 green, 32 blue and 32 star blocks, but does not force exact balance in every short eight-block window.
- A frame-shuffled round seed chooses the starting phase in the table.
- Each well owns an identical `spawn_pos`, so both wells receive the same Nth falling block even if their pieces lock at different times.
- Dynamite is intentionally not in the falling-pair table, matching the recorded table.

## Bottom-rise rows

- Restored the original weighted `garbage_pile` table.
- Dynamite remains available through its recorded table entry.
- Selection uses each well's persistent private rolling PRNG, so the stream does not restart for each row and repeatedly place dynamite in one column.
- `BLOCK_STAR+1` and `BLOCK_STAR+2` retain their recorded weighting in ROM but are normalized to logical `BLOCK_STAR` before being stored in the well.
- Existing vertical and horizontal color-match avoidance remains active.

## State size

- Replaced the three-byte shuffle-bag state with one `spawn_pos` byte.
- Removed the obsolete remembered special-column byte.
- Net savings are approximately three bytes per player while restoring the two observed ROM tables.

## Validation

`make validate` passes, including checks that:

- the falling table has 128 entries and exactly 32 of each normal falling block;
- both wells produce an identical sequence from the same round seed;
- different menu-wait seeds choose different sequence phases;
- the bottom-rise table retains dynamite;
- the rolling bottom-row stream advances instead of restarting;
- animated star frame values never enter gameplay state.
