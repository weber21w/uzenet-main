# Astrostack finish pass

Changes made in this pass:

- Fixed `ResetGame()` so it actually clears each byte of player state instead of clearing only the first byte repeatedly.
- Restored real mode selection from the title screen:
  - `SINGLE` = player 1 local, player 2 CPU.
  - `VERSUS` = both players local.
  - `UZENET` still shows the existing unavailable/error path instead of accidentally starting a game.
- Removed the forced AI/network input setup that made title choices irrelevant.
- Restored master volume with `SetMasterVolume(AS_MASTER_VOLUME)`.
- Fixed the ready-state input hack so it no longer overwrites player input every frame.
- Added a visible pause menu with `BACK` and `QUIT`.
- Made game-over `START` return cleanly to the title screen.
- Fixed garbage-line rise so empty cells are copied too, preventing stale/duplicated blocks when the stack rises.
- Fixed the falling-piece bottom-boundary check so the last well cell is valid.
- Added temporary bomb-clearing behavior in this pass; later corrected to full-row clears in CHANGES_BOMB_ROW_PASS.md.
- Prevented empty preview slots from drawing invalid tile indexes before the first piece is generated.
- Cleared the title screen before redrawing it and fixed the title star RAM-tile index bug.
- Removed the AI difficulty override inside `ProcessAI()` so configured difficulty now matters.

Validation:

- Host-side C syntax check passes using stub AVR/Uzebox headers.
- A full Uzebox build was not run in this sandbox because the relative Uzebox kernel path and AVR toolchain are not available here. Build this inside your Uzebox tree where `../../../kernel` and `../../../bin` resolve correctly.

Follow-up:

- See `CHANGES_AI_PASS.md` for the later AI scoring/simulation pass.
