# UzeDuke Pass 35

Pass 34 intentionally stopped sibling Build walls from sharing destructive
hidden-line state. That made missing geometry easier to diagnose, but the result
was both slower and visually overdrawn: every wall rebuilt a 128-column portal
aperture and geometry behind raised islands such as E1L1 sector 261 could remain
visible through the island.

Pass 35 returns the Duke renderer to one global 128-column hidden-line aperture,
but does **not** return to unordered sector-at-a-time traversal. Instead, each
sector is processed as a resumable continuation:

- walls are assigned to 16 coarse near-to-far midpoint-depth buckets;
- when a wall opens a visible portal, the current sector continuation is saved;
- the neighboring sector is processed immediately;
- only after that nearer portal branch is complete do farther sibling walls
  resume;
- up to three independent entries per sector remain allowed for Build inner
  loops/islands;
- immediate parent-sector portal ping-pong is suppressed.

This gives the aperture the same property it relies on in the Doom BSP path:
near geometry modifies the clipping window before farther geometry is allowed to
draw.

The expensive Pass-34 `build_clip_from_item()` operation is gone. Pass 34 could
clear/refill 128 clip columns once per wall; Pass 35 initializes the column
aperture once per frame and only tightens the columns actually covered by rendered
solid walls/portals.

The continuation stack is 32 x 8 bytes = 256 bytes, versus Pass 34's 24 x 11
bytes = 264 bytes, so this renderer change saves 8 bytes of static SRAM while
allowing deeper portal nesting.

No E1L1 map data changed. The packed payload remains 10,481 bytes. One-way SE7,
vertical SE11 doors, flat slopes, sky suppression, bots-off testing, and the full
test loadout remain unchanged.
