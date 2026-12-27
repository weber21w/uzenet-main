# Astrostack round UI and AI tuning pass

- Fixed READY/HUD corruption caused by passing an already RAM-offset tile index to `DrawRectangle()`, which itself uses `SetTile()`.
- Removed the 2x2 pending-garbage meters from the decorative outer margins; they were repeatedly erasing the side artwork.
- CPU-level cursor cleanup now clears the full 2x2 cursor and places the BACK cursor at the correct row.
- Replaced the bottom `ROUND/WIN/LOSS/START` stacks with one centered `VICTORY` or `DEFEAT` banner.
- START is accepted while held on the result screen, eliminating the ignored-press window during the loss sound delay.
- EASY now uses a deliberately suboptimal first-ply choice and slower movement.
- NORMAL uses the best first-ply move.
- HARD refines the top two moves with two-ply search.
- EXPERT retains the full top-four two-ply search.
