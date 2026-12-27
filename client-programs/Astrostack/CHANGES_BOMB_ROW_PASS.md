# Astrostack Bomb Row Pass

Changes in this pass:

- Changed scored bomb behavior from the previous placeholder 3x3 clear to a full-row clear.
- Updated the gameplay clear path in `ClearScoredBlocks()` so any scored bomb marks every occupied cell on its row.
- Updated the AI scoring simulation so CPU decisions value bombs using the same full-row rule.
- Preserved the existing garbage rule: scored garbage turns into a star instead of disappearing.
- Host-side C syntax check passes using stub AVR/Uzebox headers.

Build note:

- A fresh `.uze` was not built in this environment because `avr-gcc` and the Uzebox kernel tree are not available here. Build from `Astrostack/default` inside your Uzebox tree.
