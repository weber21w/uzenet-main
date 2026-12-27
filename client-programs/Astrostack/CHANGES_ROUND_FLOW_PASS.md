# Astrostack round-flow pass

Changes in this pass:

- Added single-player CPU difficulty selection before starting a match.
  - EASY maps to AI difficulty 3.
  - NORMAL maps to AI difficulty 5.
  - HARD maps to AI difficulty 7.
  - EXPERT maps to AI difficulty 8.
- Added best-of-3 style match flow.
  - Round wins are tracked for both players.
  - A round win advances to the next round on START.
  - The match returns to the title screen only after either player reaches 2 round wins.
- Added a simple top-center round-win HUD.
- Refactored round setup into StartRound() so new rounds reset wells, pieces, AI state, and player states without clearing match wins.
- Fixed scoring counters enough to make `iteration_stars` and `total_stars` useful again.
  - `iteration_stars` is reset before scoring.
  - It counts unique scored cells.
  - Bomb row expansion is included before `total_stars` is updated.
- Kept UZENET as unavailable/placeholder behavior.

Validation:

- Host-side C syntax check passes with fake AVR/Uzebox headers.
- A real `.uze` was not built in this sandbox because avr-gcc and the full Uzebox kernel tree are not available here.
