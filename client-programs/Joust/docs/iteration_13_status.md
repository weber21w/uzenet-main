# Iteration 13 status

Focus: high-score cartridge stubs, score-entry flow, and attract completion.

Implemented in this iteration:

- Added `src/hsc.c`.
- Added portable platform hooks for HSC presence/status/attract/score-entry.
- Added `InitForHsc()` RAM side effects:
  - copy HSC argument block to `$2500-$250E`
  - copy Joust logo display-list bytes to `$18B4+`
  - set `NMIModeFlag` for split-screen/HSC mode
  - populate current player/difficulty byte at `$2502`
  - populate difficulty name pointer at `$2506/$2507`
  - copy current BCD score to `$27AF+`
- Added `DoHscStatusCheck()`, `DoHscAttractMode()`, and `DoHscScoreEntry()` wrappers.
- Game-over timeout now attempts P0 score entry, optional P1 score entry, HSC attract display, then returns to attract/demo.
- Attract mode now waits through the original two TimerLo wrap-style title interval, then performs a four-slot HSC attract pass before launching the demo game.

Still intentionally incomplete:

- The default platform HSC implementation is a deterministic stub. A real emulator/backend can now wire the hooks without touching gameplay code.
- Actual HSC ROM entrypoints `$3FF7/$3FFA/$3FFD` are not called in portable C.
- Exact `$B0xx` random source bytes still need a byte-accurate ROM/address extraction.

Build check used:

```sh
make clean && make
./joust7800_port
```
