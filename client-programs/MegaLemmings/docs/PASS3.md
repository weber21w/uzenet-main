# Pass 3 - Joypad cursor fallback

Pass 3 makes the pointer interface independent of the presence of an SNES
mouse. The existing mouse path is unchanged, but without a detected mouse the
normal joypad D-pad advances the same screen-space cursor used for toolbar and
creature hit testing.

## Joypad pointer behavior

- Initial cursor position is screen center (40,32).
- D-pad movement begins at 1 pixel per 60 Hz field.
- After 12 held fields it accelerates to 2 pixels/field.
- After 36 held fields it accelerates to 3 pixels/field.
- The cursor is clamped to the 80x64 display.
- Reaching a display edge scrolls the world exactly like mouse edge scrolling.
- Hovering the fixed upper-right skill toolbar suppresses edge scrolling so the
  boxes remain easy to select.
- A is the device-independent primary click (same operation as mouse LMB).
- B cycles skills and Y centers the last selected creature.

No game logic has separate mouse/joypad assignment code: both devices feed the
same cursor coordinates and primary-click path.

## Validation

The host test verifies centered D-pad cursor movement, acceleration, lack of
unwanted direct camera motion, edge scrolling, A-click selection of the Digger
toolbar box, A-click selection/skill assignment on a creature, and Y centering.
All Pass-2 terrain, Digger, Basher, crowd, scrolling, and restart tests continue
to pass.
