# Iteration 12 status

Focus: console/menu/demo/attract control flow.

Implemented in this iteration:

- Added `src/frontend.c`.
- Added frame-driven frontend states for attract, menu, game, and pause.
- Added title setup and title border/color animation RAM side effects.
- Added game-options menu setup:
  - one-player/two-player strings
  - difficulty text copy
  - menu X-coordinate show/hide behavior
  - easter-egg down/left counters and display flag side effects
- Added menu input behavior:
  - fire/reset starts a real game
  - P1 right/left changes difficulty
  - P1 down/up selects one/two players
  - Select cycles difficulty and toggles player count after Expert wraps
  - menu debounce timers
  - long menu reset timer back to attract/demo path
- Added gameplay console switch handling:
  - Reset back to attract mode
  - Select back to game-options menu
  - Pause enter/release/press-again resume sequence with timer preservation
- Added demo-mode input routing:
  - fire starts real game
  - joystick exits to menu
  - reset returns to attract/demo path
- Added per-frame TimerLo/TimerHi increment and two-frame `GamePacingTimer` gate.
- Game-over timeout now routes back into attract/demo instead of only muting audio.

Still intentionally incomplete:

- High-score cartridge score-entry/status/attract calls are represented only by state routing, not by real HSC I/O.
- Title/logo display data is still a RAM-side approximation; actual MARIA output remains stubbed.
- The blocking 6502 loops are represented as one-step-per-frame state transitions for portability.

Build check used:

```sh
make clean && make
./joust7800_port
```
