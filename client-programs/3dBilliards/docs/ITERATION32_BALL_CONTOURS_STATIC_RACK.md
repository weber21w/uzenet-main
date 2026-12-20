# Iteration 32: ball contours and static opening rack

## Ball contours

All 401 compact Mode 13 ball tiles now reserve their outer non-transparent
boundary for palette index 1. This separates touching balls on the 8x8 rack and
keeps individual moving balls readable against the felt. Stripe and spot pixels
inside the contour are unchanged, so the rotation frame addressing remains the
same.

## Static rack

The fixed opening rack is composed from the same seeded ball frames used by the
dynamic renderer. A 6x6-tile patch covers the rack, but felt-only cells and
duplicate cells reduce it to 18 unique ROM tiles. The map is drawn after the
normal table background and before sprites.

The game hides object-ball sprites while this patch is active. The patch is
active only before the break in non-physics states. It is disabled immediately
when the shot enters `GS_PHYSICS`, and it is not used when a moving break is
paused.

Flash cost is approximately 612 bytes (576 tile bytes plus a 36-byte map), with
no static SRAM cost.
