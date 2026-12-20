# Iteration 27 — title, controls, and pause shell

The previous `GS_MENU` state immediately started a rack, so the game had no
persistent title screen or way to inspect the controls before play.

## Added

- Persistent `UZE 8 BALL` title screen with a racked table preview.
- `START` or `Y` begins a two-player local match.
- `SELECT` opens a compact controls page.
- `START` pauses during cue placement, aiming, English/elevation selection,
  called-pocket selection, or live ball physics.
- Pausing during ball movement freezes the exact simulation state.
- `START` resumes; `SELECT` abandons the rack and returns to the title.
- Game-over `START` or `Y` immediately racks another match; `SELECT` returns to
  the title screen.

The renderer statistics line is suppressed on title/help/pause screens so it
cannot overwrite shell text.

## Memory

The shell adds one saved-state byte plus small code-only state handling. It does
not allocate another screen buffer or duplicate table state.
