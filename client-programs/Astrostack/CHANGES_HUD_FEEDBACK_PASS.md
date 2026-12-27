# Astrostack HUD / feedback pass

Changes in this pass:

- Added live in-game HUD labels:
  - P1/P2 labels in local versus.
  - P1/AI difficulty glyph in single-player.
  - Chain counter shown as C2..C9 while a chain is active.
- Added side garbage-pressure pips:
  - Pending incoming garbage appears along the outside edge of each player's field.
  - Large incoming pressure uses a skull marker at the top of the pip stack.
- Improved round and match result text:
  - Winner now shows ROUND WIN / MATCH WIN / START.
  - Loser now shows ROUND LOSS / MATCH LOSS / START.
  - START prompt is shown consistently for next round or return to title.
- Replaced the unfinished UZENET title option with NET SOON.
- Replaced the old mock UZENET connect/error screen with a COMING SOON screen.
- Removed the now-unused UzenetConnect stub.
- Host-side syntax check passes using fake AVR/Uzebox headers.

Build note:

- A real .uze was not built in the sandbox because avr-gcc and the full Uzebox kernel tree were not available here.
