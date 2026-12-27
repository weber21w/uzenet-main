# Astrostack AI pass

Changes made after the initial finish pass:

- Illegal AI moves now return `AI_NEG_INF` instead of neutral `0`, so the CPU will not prefer invalid or impossible placements over merely imperfect legal moves.
- Top-move selection now skips impossible moves instead of keeping them in the best-candidate list.
- Added board-shape evaluation after simulation:
  - stack height penalty
  - total height penalty
  - covered-hole penalty
  - surface roughness penalty
  - extra top-row danger penalty
  - small bomb/star utility bonuses
- Added scratch-well danger detection so post-move danger is evaluated on the simulated result, not only on the live pre-move board.
- Weighted actual clears much higher than shape polish, so real scoring still dominates.
- Added bomb-aware AI scoring simulation. Bomb clear geometry is later corrected to full-row clears in CHANGES_BOMB_ROW_PASS.md.
- Matched garbage-clearing behavior in AI simulation: scored garbage becomes a star instead of disappearing.
- Added chain-star simulation so two-stage chain results are valued instead of ignored.
- Raised default CPU movement difficulty from 5 to `AI_DEFAULT_DIFFICULTY` 6 for a more responsive opponent.

Validation:

- Host-side C syntax check passes using stub AVR/Uzebox headers.
- A full Uzebox AVR build was not run in this sandbox because `avr-gcc` and the relative Uzebox kernel path are unavailable here.
