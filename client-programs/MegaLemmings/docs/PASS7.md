# Pass 7 - full titles and two-button mouse gameplay

## Pointer/UI split

The 224x16 tile HUD is display-only. Pointer coordinates are now always 80x64
framebuffer coordinates. There is no HUD hit-test region and no cursor marker
in the tile HUD. Moving to the top edge simply scrolls the camera upward.

Mouse gameplay is now:

- LMB: assign the selected skill to the lemming under the cursor
- RMB: cycle to the next available skill
- screen edges: scroll the world

RMB drag-panning was removed to keep RMB unambiguous. Joypad-only controls remain
A=assign, B=cycle, D-pad=cursor, Y=center, Select=pause, Start=restart.

## Full titles

UZLP is bumped to v2. Directory entries are 112 bytes instead of 96 and the
title field grows from 24 to 40 bytes. The supplied Lix collection's longest
title is 36 characters, so no level title is truncated in the pack.

Long selector titles use a ping-pong marquee: 45-field pause, one pixel per two
fields, 45-field pause at the far end, then scroll back. The tiny font also adds
apostrophe, quote, parentheses, comma, question mark, percent, ampersand,
asterisk, and underscore. Unicode smart dashes/quotes are transliterated during
pack generation.
