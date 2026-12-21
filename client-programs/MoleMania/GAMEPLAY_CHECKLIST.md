# Gameplay completion

Current target: complete original Level 1 before extending Quest to Levels 2-8.
Gameplay completeness is separate from rendering and transport test results.

## Quest

- Implemented in local build 3: original body movement frames in all four
  directions, above and below ground. Idle poses follow facing, including
  blocked movement attempts. Movement reference uses actual controller steps;
  blocked attempts are excluded. Action poses, detached dirt effects and exact
  original movement/animation timing remain incomplete.
- Implemented in local build 3: both first-room signs, with original message
  boards. Face a sign and press B; A/B/Start closes it. Reading freezes the
  world and restores the room without resetting its state.
- Implemented in local build 4: room 1-12's ball/cabbage puzzle, three fixed
  holes, Dino/Moro patrols, north door, and return path to room 1-11.
- Implemented in local build 4: buried Recovery inventory item, original
  underground hint, pause selection, Yes/No confirmation, one-use full heal,
  and persistence through room changes/death. EXIT now resumes gameplay.
- Implemented in local build 4: every fifth cabbage across rooms heals a
  quarter-heart; the pause menu displays the collected total.
- Implemented in local build 5: room 1-13's ball/cabbage layout, interior
  stone block, four patrols, fixed holes and return to room 1-12.
  A complete native input replay solves the puzzle with enemies disabled;
  active patrols are tested separately. A matching original-game playthrough
  and comparison of pull/hole rules remain pending.
- Implemented in local build 5: Surrender pickup, original hint, inventory
  selection and confirmation. The one-use bypass does not permanently clear
  the room; leaving/death restores it. Supported in rooms 1-9 through 1-13.
- Implemented in local build 7: optional room 1-14 (original grid 2), its
  complete native stone/cabbage puzzle, original sign and return to room 1-13.
  Surrender also supports this room.
- Implemented in local build 7: playable Level 1 bonus round with eight
  cabbages, 60-second deadline, farmer opponent, five-second hit penalty,
  win/loss return and a session-persistent 20-point completion flag.
  Farmer AI and bonus fidelity remain provisional; a complete win against
  the active farmer has not been verified. Outcome tests isolate scoring.
- Implemented in local build 11: fourteen additional original tutorial boards
  in rooms 1-2, 1-4, 1-5, 1-6, 1-7, 1-9 and 1-10, with B to read and
  A/B/Start to close while preserving room state.
- Missing: the interior room 1-7 board (original grid 9, cell 4,3), remaining
  adviser/dialogue interactions and original control timing. The original
  saving tutorial is readable, but saving itself is still unimplemented.
  Pause currently supports EXIT
  and Recovery/Surrender; elapsed time, map/locator and remaining commands are unfinished.
- Implemented foundation: digging/emerging, peeking, grabbing, charging,
  throwing and pushing objects, enemies, damage, pickups and room persistence.
  These still need original-game playthrough verification across Level 1.
- Needs original comparison: existing-hole entry, held-object edge cases,
  ordinary heart pickup amounts and the first heart room's state.
- Implemented in local build 9: main-route east handoff from room 1-13 to
  room 1-15, its two-ball/two-stone puzzle, two cabbages, five patrols,
  surface sign, automatic underground boss advice and return passage.
  Native inputs solve both stones and score both cabbages with patrols
  disabled; active patrols are checked separately. Surrender supports an
  untouched room 1-15. A full original-game comparison remains pending.
- Build 10 preparation: compact room routing frees 512 flash bytes, with
  34,560 cases matching build 9. Original Kangaroon opening traces are captured;
  fight rules, pushpin handling, apples and defeat remain to be verified.
- Implemented in local build 12: room 1-15's north handoff, Kangaroon arena,
  movable pins, marked jumps, apples, damage, four-hit defeat, death reset,
  session victory persistence and safe south return. A native controller-only
  replay beats active attacks without combat-state edits after entry.
  Attack timing, health, apple behavior and victory presentation are provisional;
  boss art uses one captured pose with an adapted palette. Original fidelity
  still needs verification, including additional action animation.
- Missing: level completion and saving. Remaining original gameplay differences
  listed above still need verification and correction.
- Later scope: remaining seven Quest levels and their original mechanics.

## VS

- Local build 14: bounded local movement display prediction, immutable queued
  inputs across WAIT/retries, neutral-prefix accounting and confirmed-state
  rebasing. Remote actors, interactions, sounds and checksum state remain
  authoritative. Correction smoothing is not implemented.
- Implemented: sixteen arenas, skill selection, two rounds with role swaps,
  scoring and tie breaking, hoe attacks and retrieval, cabbage regrowth,
  rematches, and two-console UzeNet synchronization.
- Local build 13: original-ROM captures supply directional surface walking,
  Jinbe's four-direction swing/throw/unarmed poses and Maggie's visit art.
  Surface Muddy is selected by actor palette/tile identity rather than fixed
  OAM slots, which changed when he surfaced in the original engine.
- Local build 13: quarter-pixel movement reproduces observed 1.25-pixel
  surface/tunnel and 0.75-pixel new-soil speeds. Boots add 0.5 pixels per tick
  for 600 ticks, collect at tile alignment and no longer randomly respawn.
  Muddy's values are measured in original WRAM; Jinbe's shared boot rule
  still needs a separate original trace.
- Local build 13: Maggie enters after 900 ticks, visits for 325, leaves a
  hole after another 90 and repeats on a 925-tick interval. Targets use the
  port's synchronized RNG; exact original selection remains unverified.
- Partial: Muddy's action poses, fine animation timing, collision tolerances,
  pulling/throwing edge cases and original Maggie target selection.
- Partial: original gameplay music and hoe effects are converted; other
  action sounds share Quest patches and transition cues remain unfinished.
- Verified in paired AVR fixtures: synchronization, sound, loss recovery,
  checksum checks and cancel/rejoin. These fixtures accelerate round endings.
- A short two-browser gameplay test connected through the public relay.
  The longer match/rematch/rejoin test is now available in
  `tools/test_vs_browser_full.js`. Build 14 still records a missed video frame
  around ticks 881/882; see `release-build14.json` for the tested binary.
  Long-match rendering timing remains a release gate. The latest build 14
  revision fixes the AVR stack gate: 138 untouched bytes, with 96 required.
- Unverified: physical consoles and Wi-Fi. Passing emulator tests does not
  establish hardware readiness or complete original-game fidelity.

Passing graphical pixel comparisons does not establish that every gameplay
action, animation or original interaction has been implemented.
