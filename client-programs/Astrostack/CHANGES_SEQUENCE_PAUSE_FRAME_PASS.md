# Astrostack sequence, pause, and frame-corner pass

## Falling-piece sequence

- Replaced direct use of the kernel-global PRNG for falling pieces with a private
  per-player 16-bit LFSR stream.
- Added a packed eight-block shuffle bag containing exactly two RED, two GREEN,
  two BLUE, and two STAR blocks.
- Both wells start from the same LFSR and empty bag state, so the Nth falling
  block is identical on both sides even when the players lock pieces at different
  times.
- The menu/READY frame seed still advances once per VSync and is locked only
  when the countdown starts.
- Avoids long STAR droughts and low-bit LFSR correlations.

## Bottom-rise rows

- Removed the fixed `garbage_pile` lookup sequence.
- Added procedural row generation from each player's saved `rolling_lfsr`.
- Both wells begin with the same rise-row seed; each well advances its own copy
  according to the number of rows it receives.
- A row contains at most one special block.
- Special blocks are always base-form STAR or BOMB values; animation-frame tile
  values are no longer inserted as separate logical blocks.
- Consecutive special rows cannot use the same column.
- Normal colors are selected while avoiding the first color above and the color
  immediately to the left.
- The updated LFSR state is stored after every row, preventing the same ROM-like
  pattern from restarting on each rise.

## Pause behavior

- Pause is now handled as a global state before either well executes gameplay
  logic.
- Opening the pause menu returns from `ProcessLogic()` immediately so the other
  well cannot receive an extra update.
- AI planning, STAR animation, particles, and `global_frame` stop while paused.
- Particle sprites are hidden during pause and resume with unchanged lifetime
  after CONTINUE.

## Well-frame corners

- Removed the obsolete outer-margin player HUD updates that cleared the top-left
  tile of well 1 and top-right tile of well 2 every frame.
- The border-backed round-win counters remain in place.

## Validation

`make validate` now also verifies:

- identical deterministic 64-block sequences for both wells;
- exactly two of every playable block in each eight-block bag;
- changing the pre-round seed changes the opening sequence;
- saved/nonrepeating bottom-rise PRNG state;
- at most one special per row and no repeated special column;
- global pause freezing of gameplay animation and AI;
- no outer HUD call can erase the well-frame corners.
