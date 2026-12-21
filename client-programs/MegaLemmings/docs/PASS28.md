# Pass 28 - SPI-backed hatches and sparse exits

Pass 28 removes the fixed four-hatch/four-exit curation limit while preserving
Pass 27's 96x64 renderer, streamed world, 60-lemming pool, torus handling, and
deterministic link mode.

## Runtime representation

`LevelMeta` remains exactly the same host size as Pass 27 (111 bytes packed).
Two metadata bytes encode total hatch count (6 bits), total exit count (5 bits),
ploder mode, and TORUS_X/TORUS_Y. The first four hatch/exit coordinates stay in
the existing inline directory area for the low-cost animated overlay and
selector markers.

The complete gadget data is appended to the resident hazard stream as a `G10`
trailer:

- 8-byte gadget header
- 5 bytes per hatch: X, Y, direction
- a shared sparse tile lookup with variable records: hazard-only, exit-only, or combined

Spawning reads exactly one hatch record from SPI. `World_ExitAt()` uses the same O(1) tile lookup as hazards, so exit cost is independent of the authored exit count.
Static gadget artwork beyond the first four is baked into visual chunks.

## Catalog

Pass 27: 605 solo levels.
Pass 28: 629 solo levels (+24), plus hidden Invertislands link entry.

Notable newly accepted maps:

- `We all jump across`: 44 hatches / 1 exit
- `Minefield`: 30 hatches / 1 exit
- `Mice in the Pipeline`: 22 hatches / 2 exits
- `The Turnaround Compendium`: 16 hatches / 12 exits
- `Six Houses makes One`: 6 hatches / 6 exits / 60 lix

The first 605 solo selector positions are unchanged.

After Pass 28, the 874-level bundled solo/tutorial source scan has only two
remaining exclusion classes:

- triggered traps/flingers: 181 levels (156 single-reason)
- population above 60: 89 levels (64 single-reason)
- overlap between both: 25 levels

Thus 245 levels remain excluded.
