# Iteration 26 status

Focus: riderless hunter recovery / rider pickup exactness.

Added deterministic regression tests around the existing `AutoPilotBirdLogic()` recovery path for states `$14` through `$17`:

- `$14` seeking rider:
	- normalizes X velocity from direction through the original ASL behavior
	- clamps upward/downward Y velocity the way the original handler does
	- enters `$15` prepare-slide when horizontally close enough
- `$15` prepare-slide:
	- starts `$16` slide only when the rider is still vertically valid
	- sets skid direction, bumps Y down one pixel, and loads the `$04` slide/charge timer
	- reverses direction and returns to `$14` on vertical fail
- `$16` sliding:
	- holds state while skid direction is active
	- enters `$17` final approach after the skid clears
	- picks up the rider immediately if X coordinates match
- `$17` final approach:
	- drives X velocity from direction
	- waits until X coordinates match
	- removes the rider, decrements `EggsPresentCount`, clears prey, and returns the hunter to normal state

No gameplay code change was needed in this iteration; the added tests passed against the current implementation.
