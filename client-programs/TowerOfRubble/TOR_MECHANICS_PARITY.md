# Tower of Rubble Mechanics Parity Notes

Goal: keep the Uzebox version's sound, video, menus, networking, save data, and music pipeline native to Uzebox, while matching the **gameplay rules and cadence** of the C64 / Atari 2600 versions as closely as practical.

## Reference binaries in this pass

- C64: `Tower of Rubble 64.d64`, 174,848 bytes
- Atari 2600: `Tower-of-Rubble-NTSC-demo-2022.bin`, 8,192 bytes
- Uzebox source: `TowerOfRubble_music_build_assets_pass.zip`

The 2600 binary is directly useful for player-action timing because the Uzebox source already contains a translated 2600 movement script table.  The C64 disk is useful for rule comparison, but should be treated as a behavioral reference rather than a graphics/audio/UI target.

## What should match

### Player mechanics

- Walk / run cadence.
- Turn-around delay and facing rules.
- One-tile hop behavior when walking off a ledge.
- Falling speed and ledge-grab opportunities.
- Hanging grace delay before input takes effect.
- Climb-up and climb-down transitions.
- Push-off jump from a ledge hang.
- Crush/death behavior when a block appears where the player is climbing or hanging.

### Hazard mechanics

The Uzebox implementation now keeps these values named in `TowerOfRubble.h` so they can be adjusted while comparing to C64 / 2600 captures:

- Primary single-block drop: every `TOR_PRIMARY_DROP_FRAMES` frames.
- Tall vertical drops: first appear at primary drop count 8, then recur after seven intervening single drops (an eight-drop period).
- Wide vertical drops: first appear at count 11, then recur after seven intervening single drops (an eight-drop period).
- Horizontal beam: first appears at count 30, then every 15 primary drops.
- Island dissolve: first appears at count 11, then every 10 primary drops.

These are deliberately expressed in **drop counts**, not seconds, so presentation timing can change without silently changing gameplay difficulty.

### Collision rules to verify next

- Standing on normal ground versus dissolving ground.
- Whether falling beams may land on lava/water.
- Whether wide/tall/horizontal beams can target columns already in another beam event.
- Horizontal beam row selection: original-like random row versus current topmost-ground-biased row.
- Whether a hanging player should be released or killed when the grabbed block is destroyed.
- Whether a climbing player is killed immediately if a new block occupies the climb target.

### Scoring / round rules

- Current source increments score once per successful primary drop for each living player.
- Survival/match mode awards the round to the last enabled live player.
- High-score entry and match-points UI are Uzebox-native and do not need to match C64/2600 presentation.

## Current source status

Already implemented:

- 2600-derived script table for player movement.
- Script-driven walk, hop, jump, flip, climb, and death animation support.
- Beam hazard families: primary, tall, wide, horizontal, and island dissolve.
- Round winner selection for survival/match play.
- Music/SFX asset pipeline distinct from the reference versions.

Changed in this pass:

- Replaced magic hazard-count literals in `TorAdvanceHazardSchedule()` with named gameplay constants.
- Added this parity document as the mechanics source-of-truth for future comparisons.

## Recommended next implementation pass

Add a small debug overlay or compile-time trace that prints/logs:

- `beam_drop_count`
- active hazard type and target column/row
- player state number
- player tile coordinate
- score increment event

That will make side-by-side emulator capture comparison much faster than visual inspection alone.

## Pass 2: parity trace overlay

Added a disabled-by-default mechanics trace overlay controlled by `TOR_PARITY_DEBUG` in `TowerOfRubble.h`.

When enabled, it draws compact side-by-side comparison data during gameplay:

- completed primary drop count
- bitfield of hazard families started on the last completed primary drop
- last hazard target column or row
- player 0 state number
- player 0 tile X/Y coordinate
- player 0 score

Hazard trace bitfield values:

- `1` = primary single-block drop completed
- `2` = tall vertical beam slot 0 started
- `4` = tall vertical beam slot 1 started
- `8` = tall vertical beam slot 2 started
- `16` = wide vertical beam started
- `32` = horizontal beam started
- `64` = island dissolve started

This is meant for emulator capture comparison against the C64/2600 versions.  Normal builds keep `TOR_PARITY_DEBUG` set to `0`, so the overlay has no presentation impact.

## Pass 3: player cadence trace overlay

Added a disabled-by-default player cadence trace that is compiled only when `TOR_PARITY_DEBUG` is set to `1`.

The debug overlay now includes player-0 cadence fields in addition to the hazard trace:

- `S` = current player state number, masked without the facing bit.
- `F` = number of frames spent in the current state, saturating at 255.
- `EV` = per-frame player event bitfield.
- `SP` = current 2600 movement script table offset.
- `SD` = current script delay counter.

Player event bitfield values:

- `1` = state changed this frame.
- `2` = facing direction changed this frame.
- `4` = 2600 movement script started this frame.
- `8` = 2600 movement script ended this frame.
- `16` = player was killed this frame.

Also replaced the hard-coded ledge-hang input delay with `TOR_HANG_GRACE_FRAMES`.  It defaults to 6 frames to preserve existing behavior, but is now a named gameplay constant for C64 / 2600 comparison.

## Pass 4: collision / ledge trace overlay

Added a disabled-by-default player collision trace, compiled only when `TOR_PARITY_DEBUG` is set to `1`.

The debug overlay now includes a fourth row for player 0:

- `CO` = collision / ledge event bitfield for the current frame.
- `CX` = tile X coordinate associated with the last collision-relevant event.
- `CY` = tile Y coordinate associated with the last collision-relevant event.

Collision event bitfield values:

- `1` = player entered falling state.
- `2` = player landed on support.
- `4` = player grabbed a ledge.
- `8` = grabbed ledge disappeared.
- `16` = a block occupied the hand / ledge space while hanging.
- `32` = player was crushed during climb/climb-down validation.
- `64` = manual drop input was accepted.
- `128` = player fell into lava / below the playfield.

This pass is instrumentation-only.  It does not intentionally change movement, collision, hazard, score, audio, video, or UI behavior in normal builds.  Its purpose is to make side-by-side emulator capture comparisons easier when checking the C64 and Atari 2600 mechanics for ledge grabs, fall starts, manual drop timing, and crush behavior.

## Pass 5: death / score trace overlay

Added debug-only death and scoring trace fields under `TOR_PARITY_DEBUG`.

The overlay now includes:

- `DF` = player-0 death reason bitfield for the current frame.
- `DX` = tile X associated with the death reason, or `255` if row-only / none.
- `DY` = tile Y associated with the death reason, or `255` if column-only / none.
- `SF` = score event bitfield for the current frame.
- `SM` = bitmask of players that received score this frame.

Death reason bitfield values:

- `1` = generic point hit.
- `2` = primary single-block column impact.
- `4` = tall vertical beam column impact.
- `8` = wide vertical beam column impact.
- `16` = horizontal beam row impact.
- `32` = crush during climb / climb-down validation.
- `64` = lava / below-playfield death.

Score trace values:

- `SF` bit `1` = one or more players received the normal survival score increment this frame.
- `SM` bit `0..3` = corresponding player received that increment.

This pass is still instrumentation-only for normal builds.  It changes the internal debug path so beam-impact deaths can be distinguished from crush and lava deaths during side-by-side C64 / Atari 2600 capture review.

## Pass 6: round / match flow trace overlay

Added debug-only round and match boundary trace fields under `TOR_PARITY_DEBUG`.

The overlay now includes three more compact rows:

- `RF` = round / match flow event bitfield.
- `RW` = round or match winner, or `255` for draw / none.
- `RA` = enabled players alive at the captured boundary.
- `RL` = live-count threshold used by the active round-end rule.
- `MP` = configured match points.
- `AW` = player who would receive the round point, or `255`.
- `AP` = that player's post-award match point total, or `255`.
- `RD` = completed primary drop count at the boundary.
- `GF` = global frame count at the boundary.
- `W` = captured match-win totals for players 0..3.

Round / match flow event bitfield values:

- `1` = title/setup was exited into a local game.
- `2` = a new round started.
- `4` = a round ended.
- `8` = the round used scoring-mode end rules.
- `16` = the round used survival/match end rules.
- `32` = a winner was selected.
- `64` = draw / no winner.
- `128` = overall match victory was reached.

This is intended to catch parity problems where the C64 / Atari 2600 versions award a round, declare a draw, or advance match points at a slightly different boundary than the Uzebox version.  Normal builds remain unchanged while `TOR_PARITY_DEBUG` is `0`.

## Pass 7: input / action decision trace overlay

Added debug-only input and accepted-action trace fields under `TOR_PARITY_DEBUG`.

The overlay now includes two more player-0 rows:

- `IN` = raw input sample captured immediately after `ReadJoypad()` / `AIThink()`.
- `IP` = newly pressed input bits for this frame (`pad & ~last_pad`).
- `AC` = accepted gameplay action bitfield produced by the current state/input decision.
- `AX` = tile X associated with the accepted action, or `255` when no action was accepted.
- `AY` = tile Y associated with the accepted action, or `255` when no action was accepted.
- `AF` = global frame on which the accepted action was captured.

Accepted action bitfield values:

- `1` = ledge grab input was accepted from idle.
- `2` = climb-up input was accepted.
- `4` = climb-down input was accepted.
- `8` = manual drop from hang was accepted.
- `16` = push-off jump from hang was accepted.
- `32` = turn / flip input was accepted.
- `64` = run/walk continuation was accepted.
- `128` = hop over missing support was accepted.

This pass is useful for separating three cases that looked identical in previous captures: an input was not sampled, an input was sampled but blocked by terrain/state rules, or an input was accepted and converted into a specific gameplay action.  Normal builds remain unchanged while `TOR_PARITY_DEBUG` is `0`.

## Pass 8: rejected input / blocked decision trace overlay

Added debug-only rejected-input trace fields under `TOR_PARITY_DEBUG`.

The overlay now includes two more player-0 rows:

- `RJ` = sampled input / state decision that was rejected or blocked this frame.
- `RX` = tile X associated with the blocked decision, or `255` when none.
- `RY` = tile Y associated with the blocked decision, or `255` when none.
- `RG` = global frame on which the rejected decision was captured.

Rejected-input bitfield values:

- `1` = input was sampled while the player was still inside the ledge-hang grace window.
- `2` = climb / grab input was sampled, but no ledge existed at the tested side tile.
- `4` = climb / grab input was sampled, but the hand / ledge clearance tile was blocked.
- `8` = climb-down / drop-from-top input was sampled, but the target ledge space was blocked.
- `16` = run / walk input was sampled, but the side tile was blocked.
- `32` = hang push-off input was sampled in the wrong direction for the current facing / ledge side.
- `64` = reversal input was sampled while the movement script could not accept that reversal.
- `128` = a run script ended because the held direction was released.

This closes the gap left by Pass 7. Captures can now separate four cases: input was not sampled, input was sampled but ignored by a grace/state lockout, input was sampled but blocked by terrain, or input was sampled and accepted into a gameplay action.

Also cleaned up a duplicate assignment in the collision trace helper. Normal builds remain unchanged while `TOR_PARITY_DEBUG` is `0`.

## Pass 9: hazard target selection trace overlay

Added debug-only hazard target selection tracing under `TOR_PARITY_DEBUG`.

Previous passes could show which hazard fired and which target was eventually used, but they did not explain how the target was chosen.  This pass adds a compact chooser trace so C64 / Atari 2600 capture comparisons can distinguish random target selection from deterministic fallback behavior.

The overlay now includes two more hazard rows:

- `HS` = hazard selection bitfield for target chooser events this frame.
- `HC` = last candidate column / row / PRNG roll examined by the chooser, or `255`.
- `HR` = accepted result column / row, or `255` on failure.
- `HA` = random or tie attempts consumed by that chooser.
- `HE` = chooser-specific extra context.
- `HN` = number of chooser events traced this frame.
- `HF` = global frame when the chooser trace was captured.

Hazard selection bitfield values:

- `1` = primary single-block drop column chooser.
- `2` = tall vertical beam column chooser.
- `4` = wide vertical beam base-column chooser.
- `8` = horizontal beam row chooser.
- `16` = island dissolve run chooser.
- `32` = random candidate accepted / random tie affected result.
- `64` = deterministic fallback scan / non-random structural choice used.
- `128` = chooser failed to find a valid target.

`HE` meaning depends on the chooser:

- Primary drop: fallback scan direction, `1` for left-to-right, `0` for right-to-left, or `255` for direct random hit.
- Wide beam: avoided base column used when selecting the second wide pair, or `255` for the first pair.
- Horizontal beam: first detected ground row before selecting the beam row.
- Island dissolve: selected island run width.

`HN` is intentionally included because more than one hazard can begin on the same primary-drop boundary.  The bitfield accumulates all chooser categories for that frame, while `HC` / `HR` / `HA` / `HE` contain the most recent chooser's details.  If `HN` is greater than `1`, use the accumulated `HS` bits to know which target choices occurred and treat the scalar chooser fields as the last one captured.

This pass is instrumentation-only for normal builds.  It does not intentionally change the PRNG call count or target selection order while `TOR_PARITY_DEBUG` is `0`.

## Pass 10: parity frame signature overlay

Added a debug-only deterministic frame signature under `TOR_PARITY_DEBUG`.

The previous traces identify individual decision points, but a long C64 / Atari 2600 comparison still needs a quick way to tell whether two captures are still synchronized.  This pass folds the current frame's gameplay state into compact checksums that can be read from emulator video or screenshots.

The overlay now includes one more row:

- `FS` = frame signature for the current captured frame.
- `RS` = rolling signature accumulated across the current round/map.
- `MS` = playfield / VRAM map signature folded into `FS`.
- `FC` = number of frame signatures captured since the current map loaded.

`FS` includes gameplay state that should matter for mechanics parity:

- global frame and primary drop count
- active hazard timers and selected targets
- hazard trace and target-selection trace fields
- game state, player enable masks, player type mask, player order
- player position, state, sprite/script fields, input samples, score, and debug event flags
- the map signature `MS`

`MS` hashes the current VRAM tile map, so terrain erosion / raised rubble / beam placement differences show up even when player state temporarily matches.  `RS` is the long-running comparison value: if two builds receive the same input and are still mechanically synchronized, `RS` should continue to match frame-by-frame.  A mismatch in `RS` tells us which frame diverged; the surrounding trace rows then tell us whether the cause was input, collision, hazard selection, scoring, or round flow.

This is still instrumentation-only.  Normal builds remain unchanged while `TOR_PARITY_DEBUG` is `0`.

## Pass 11: persistent cross-platform mechanics event latch

Added a debug-only persistent event recorder under `TOR_PARITY_DEBUG`.

The one-frame trace rows are useful when stepping an Uzebox emulator, but they can disappear before a C64 / Atari 2600 video comparison reaches the same visible action.  The new event latch keeps the most recently recorded notable mechanics event on screen until another event replaces it.

The overlay now adds these rows:

- `EN` = notable-event count since the current map loaded.
- `EF` = categories that occurred in the latched event frame.
- `EP` = player selected for the compact detail record, or `255` for a map/round event.
- `ED` = source-specific detail flags for that selected event.
- `EG` = global frame at the event.
- `EX` / `EY` = tile or boundary context associated with the event.
- `EB` = primary drop count at the event.
- `ES` = selected player's complete state, or `game_state` for a non-player event.
- `EI` = selected player's raw input sample.
- `LF` = frame signature latched with the event.
- `LR` = rolling signature latched with the event.
- `LC` = captured-frame number latched with the event.

`EF` category bits are:

- `1` hazard start or target selection
- `2` player state/script transition
- `4` collision, landing, grabbing, falling, or crush event
- `8` accepted gameplay action
- `16` rejected input decision
- `32` death
- `64` score event
- `128` title/round/match boundary

More than one category may be set on the same frame.  For example, a primary drop that kills a player and awards survival score can set hazard, collision, death, and score bits together.  The compact `EP` / `ED` / `EX` / `EY` detail record uses this priority order:

1. death
2. collision
3. accepted action
4. edge-triggered rejected input
5. hazard start
6. hazard target selection
7. score
8. state/script transition

Repeated rejected decisions caused by holding a direction are not continually re-latched.  They are recorded on the input edge, while `TOR_REJECT_TRACE_RELEASE_STOP` remains recordable because releasing the direction is itself the relevant edge.

Round and match boundaries are latched directly, including screens that do not execute another normal `UpdateMap()` frame.  The title-exit trace was also moved after `LoadMap()` in the debug path so the map reset no longer immediately erases it.  Normal gameplay remains unchanged while `TOR_PARITY_DEBUG` is `0`.

## Pass 12: recent mechanics-event history ring

Added a debug-only eight-record event-history ring under `TOR_PARITY_DEBUG`.

The persistent latch from Pass 11 preserves only the newest notable event.  That is enough for a single-frame comparison, but deaths and round boundaries often need the immediately preceding action, collision, or hazard selection to explain the result.  This pass copies every persistent event latch into a fixed-size circular history before the next event can replace it.

The history storage is compiled only when `TOR_PARITY_DEBUG` is enabled:

- `TOR_PARITY_EVENT_HISTORY_DEPTH` = number of retained records; currently `8`.
- `tor_parity_event_history[]` = circular array of full `TorParityEventRecord` entries.
- `tor_parity_event_history_head` = next array slot that will be overwritten.
- `tor_parity_event_history_count` = valid records currently retained, up to the configured depth.

Each retained record includes:

- notable-event sequence number
- global gameplay frame and signature-capture number
- frame and rolling parity signatures
- combined `TOR_EVENT_TRACE_*` category flags
- selected player and source-specific detail flags
- tile/context coordinates
- player/game state and raw input sample
- primary drop count

After eight records, the oldest record is overwritten.  The overall `EN` event count continues independently, so a debugger can distinguish ring position from total event order.

The overlay adds three compact rows:

- `HC` = valid history records currently retained.
- `HH` = next history slot to be written.
- `HD` = configured history depth.
- `H1` = event immediately before the current persistent latch.
- `H2` = event two notable events before the current latch.

For `H1` and `H2`:

- `G` = global frame.
- `F` = combined event-category flags.
- `P` = selected player, or `255` for a map/round event.
- `D` = source-specific selected detail flags.

The complete eight-record array remains available to an emulator debugger or RAM watch even though the on-screen overlay shows only the two preceding records.  This keeps the overlay within the normal tile height while preserving enough history to reconstruct short cause/effect chains such as input → ledge grab → hazard start → collision → death → score → round end.

Normal gameplay builds remain unchanged while `TOR_PARITY_DEBUG` is `0`.

## Pass 13: reference-backed movement-script audit

Added a host-side reference verifier instead of extending the runtime overlay again.

`tools/verify_reference_mechanics.py` reconstructs the logical Atari 2600 movement-script bytes from the readable `TOR_SPR()` / `TOR_MOVE()` initializer in `TowerOfRubble.c`.  It deliberately uses the original `TOR_FR_2600_xx` suffix numbers rather than the translated Uzebox sprite numbers, then searches the supplied 8 KiB ROM for the complete sequence.

The supplied reference ROM produced one exact match:

- table length: `0xA5` / 165 bytes
- ROM offset: `0x0C00`
- complete byte-for-byte result: pass

This confirms the named Uzebox script starts and the full frame/command/terminator stream against the 2600 binary.  The decoded command semantics also agree with the 2600 interpreter:

- bit `0x01` selects the longer script-entry cadence
- bits `0x02` and `0x04` move horizontally relative to facing
- bits `0x08`, `0x10`, and `0x20` move vertically
- bit `0x40` triggers 2600 audio only and is correctly excluded from Uzebox movement
- bit `0x80` flips facing

The audit reports these native 60 Hz script durations:

- walk A: 16 frames, +8 relative X
- walk B: 16 frames, +8 relative X
- climb up: 33 frames, +8 relative X / -8 Y
- climb down: 33 frames, -8 relative X / +8 Y
- drop down: 8 frames, +8 Y
- jump: 22 frames, +8 relative X and one facing flip
- hop: 21 frames, +8 relative X
- flip: 10 frames and one facing flip
- death: 16 frames and one facing flip

Added `TOR2600_SCRIPT_TABLE_BYTES` plus a file-scope compile-time size check so accidental table insertion/removal fails the build instead of silently shifting all later script starts.

The same tool inventories the supplied C64 D64 without copying the reference media into the project.  It found the main 20,364-byte `TOWER OF RUBBLE` PRG and a 20-byte `DATA` PRG.  Optional extraction is available for subsequent disassembly work.

Generated audit outputs are stored in `reference-audit/`:

- `reference_audit.md`
- `reference_audit.json`
- `tor2600_script_timeline.csv`

This pass does not change gameplay behavior.  It establishes that future movement-parity work should focus on state-entry rules, collision decisions, and hazard behavior rather than the already verified 2600 script byte stream.

## Pass 14: reported gameplay defect corrections

This pass changes gameplay behavior in response to hardware/emulator observations rather than adding more trace instrumentation.

### Wide/tall beam outline-column fix

The two-column-wide hazard is emitted as two independent two-column sets.  Its renderer, and the tall-beam renderer, previously treated the transient animated endpoint tile (`FIRST_BEAM_BLOCK_TILE` range) as solid support on the following frame.  Each frame therefore stopped one tile higher and wrote another endpoint marker, producing the reported columns of square outlines—most visibly as two sets of two columns.

Transient beam endpoint markers are now overwritten by the continuing beam animation.  Only permanent ground or lava stops a tall/wide beam.  This preserves the intended one- or two-tile endpoint display without allowing the marker to stack upward.

### Hang push-off jump direction fix

The verified 2600 jump script begins with movement command `0x80`, which flips facing.  The Uzebox hang-input code was also flipping facing before starting the script.  Those two flips cancelled, causing a push-off jump to travel back toward the block being held and potentially finish inside it.

Both manual pre-flips were removed.  The verified script now performs the single required facing change and moves away from the held wall.  The complete 165-byte script table still matches the Atari 2600 ROM at offset `0x0C00`.

### AI commitment, stopping, and anti-thrashing

AI movement now uses per-player direction commitment, hold time, and pause time:

- a chosen route is held for 40–71 frames unless it becomes immediately invalid;
- completed movement commitments pause for 8–23 frames;
- `FLIP`, `HOP`, and `JUMP` retain the established intent instead of being reconsidered every video frame;
- a blocked AI pauses when neither route is safe instead of alternating left/right commands;
- hanging AI prefers climbing when clearance exists and otherwise waits;
- AI decision state resets on every map load.

The new state consumes 12 bytes of static RAM for four players.

### Solo death and round-flow fix

Only players with `pstate < STATE_DYING` can receive primary-drop score increments.  Dying, high-score-entry, and dead players therefore cannot continue accumulating score.

When no physically live player remains, map/hazard updates freeze while the death animation and optional high-score entry continue.  A one-player game now ends after that round and returns to the title instead of starting another match round.  The round-end label is `GAME OVER` for a solo game.

### One-time boot intro

The boot presentation is now called through `TorRunBootIntroOnce()`.  Returning to the title from a game, pause-menu quit, solo game over, or match victory cannot replay `Intro()` during the same boot.

### Validation

- Host C syntax check passed with `TOR_PARITY_DEBUG=0`.
- Host C syntax check passed with `TOR_PARITY_DEBUG=1`.
- `TOR_PARITY_DEBUG` is now guarded with `#ifndef`, so a build flag can actually enable the overlay.
- Reference audit still passes: all 165 movement-script bytes match the Atari 2600 ROM at `0x0C00`.

## Pass 15: climb destination and turn-frame corrections

This pass corrects two player-state defects reported during live testing.

### Layout-dependent death at climb completion

The original Uzebox climb renderer left the player's logical `px` / `py` fixed and moved only the displayed sprite with temporary offsets.  Its crush test therefore always examined one fixed map tile: the empty tile where the player would stand after climbing onto the ledge.

The verified Atari 2600 script integration changed climbing to update `px` / `py` directly.  The old test was still recomputing `cx` / `cy` from those moving coordinates each frame.  Near the end of the animation it could inspect a tile beyond or above the real destination.  A solid block in that unrelated cell caused an immediate `STATE_DYING` transition even though no beam or falling block touched the player.  This explains why the problem occurred only on particular layouts.

The climb code now latches the actual top destination tile when the action begins:

- climbing up from a hang stores the empty tile diagonally above the held block;
- climbing down from a standing position stores the current top tile;
- reversing between climb-up and climb-down preserves the same top tile;
- crush checks use only that fixed tile rather than following the animated player coordinates;
- climb completion snaps to the exact top or hang tile, preventing sub-tile drift after reversals or non-aligned grabs.

The fix adds eight bytes of static RAM for four players (`pclimb_top_x[]` and `pclimb_top_y[]`).

### Raised-hands flash while changing direction

The verified 2600 flip script begins with logical animation frame 32 and movement command `0x80`.  Frame 32 is translated to sprite index 0 in the custom Uzebox sprite sheet.  That image belongs to the jump-style art, so it appeared as a brief raised-hands or flailing frame whenever a turn began.

The script bytes, direction flip, and ten-frame duration remain unchanged.  Only the displayed image for that first script entry is replaced with the first proper turn sprite (`TOR_FR_2600_28`).  The next script entry already uses the same frame, so the turn now begins cleanly without a visual pop.

### Validation

- Host C syntax check passed with `TOR_PARITY_DEBUG=0`.
- Host C syntax check passed with `TOR_PARITY_DEBUG=1`.
- Reference audit still passes: all 165 movement-script bytes match the Atari 2600 ROM at `0x0C00`.

## Pass 16: adjacent jump grab, solo reset, and tall-beam completion fixes

This pass addresses four defects reported during live one-player testing.

### Immediate wall grab during a hang push-off

The jump collision code deliberately waited until the player had moved a full
eight pixels before allowing another ledge grab.  At that point it derived the
candidate wall from the player's new tile coordinate and checked one tile
farther in the direction of travel.  When the player started between two
adjacent walls, this skipped the opposite wall, allowed the player to enter its
tile, and then grabbed the following wall.

Jump grabs now test the pixel immediately beyond the leading edge of the
8-pixel player sprite on every script update.  On contact, the player is snapped
to the tile beside the nearest wall and to the wall's tile row before entering
`STATE_HANG`.  The same test runs immediately after starting a push-off, so a
wall directly across the one-tile player gap is grabbed without being crossed.
The original wall is behind the player after the verified script's initial
facing flip, so it is not accidentally re-grabbed.

### High-score EEPROM stack corruption and apparent intro replay

An Uzebox `EepromBlockStruct` contains a 16-bit block ID followed by 30 bytes of
application data.  The five score records are exactly six bytes each and fill
`data[0]` through `data[29]`.

The previous high-score code incorrectly added a second four-byte header inside
`data[]`.  The last record therefore read and wrote through `data[33]`, four
bytes beyond the structure.  Because the structure is local to `HighScore()`,
this could corrupt neighboring stack data or a return address.  The resulting
symptoms match the observed apparent reboot/intro replay and later inconsistent
zero-score state.

The score table now:

- stores all five records contiguously at `data[0..29]`;
- includes compile-time checks for the kernel payload and default-table sizes;
- checks that stored scores are in descending order;
- restores and writes the defaults when a block from the broken layout is
  detected;
- refuses to enter name entry for a zero-point run.

`TorRunBootIntroOnce()` remains the only normal call path to `Intro()`.  With the
out-of-bounds score writes removed, returning from a solo loss should remain in
the same boot and go directly through game-over/high-score display to the title.

### Two-block vertical beam lower marker

The tall-beam completion scan encounters the upper temporary endpoint marker
first.  It converted that marker into permanent ground but checked the tile
above it for the second marker.  The second marker is below, so the lower block
remained as an animated square outline.

Completion now checks and converts the marker immediately below the first one.
Both vertically stacked blocks become permanent ground together.

### Validation

- Host C syntax check passed with `TOR_PARITY_DEBUG=0`.
- Host C syntax check passed with `TOR_PARITY_DEBUG=1`.
- All five high-score records are confined to EEPROM payload indices `0..29`.
- Reference audit still passes: all 165 movement-script bytes match the Atari
  2600 ROM at `0x0C00`.

## Pass 17: gap-hop, airborne ledge, and star-collision corrections

This pass addresses four related movement/collision defects observed during live
playtesting.

### One-cell gap hop

A normal translated 2600 hop script contains eight horizontal pixel movements,
which moves one Uzebox tile.  Starting the script while still standing on the
source block therefore placed the player in the empty support cell at the end of
the animation, where the falling logic could grab a nearby wall instead of
landing beyond the gap.

The game now recognizes the exact safe one-cell-gap layout before starting the
hop:

- the adjacent support cell is empty;
- the body cell two columns away is clear;
- the support cell two columns away is solid.

Only in this case, the existing 21-frame hop animation applies two horizontal
pixels for each of its eight movement commands.  It crosses sixteen pixels
smoothly and lands on the block beyond the gap.  Other hops retain the original
eight-pixel translation and can still fall or grab a valid ledge.

This adds four bytes of static RAM (`phop_long[]`) for four players.

### Minimum visible jump frame

A hang push-off previously called ledge collision immediately after starting the
jump script.  Since the first script command flips direction without horizontal
movement, a directly adjacent opposite wall could be converted to `STATE_HANG`
in the same update and no jump pose was displayed.

The same-update collision call has been removed.  The first jump pose is now
visible for at least one video frame before an adjacent ledge may be grabbed.

### Invalid elevated ledge snap

The jump rises only three pixels.  The previous collision code used
`py >> 3`; moving from a tile-aligned Y coordinate upward by one pixel therefore
selected the tile row above.  A block one full tile higher could be detected
after only one pixel of movement, and the player was snapped upward into a hang.

Airborne ledge collision now:

- rounds around the player's vertical midpoint using `(py + 4) >> 3`;
- requires the contacted wall block to have empty space above it;
- requires the player's hanging cell to be empty;
- uses the same rule for ordinary hops and hang jumps.

A solid tile in the middle of a taller column is no longer treated as a
catchable ledge.

### Decorative star tiles reported as solid

`IsSolidT()` and `IsSolidP()` previously indexed VRAM before checking whether the
requested coordinate was on screen.  Expressions such as `cy - 1` can wrap to
255 at the top edge, causing an unrelated byte outside VRAM to be interpreted as
a ground tile.  The apparent collision depended on surrounding memory and could
line up visually with particular star tiles.

Both collision entry points now reject off-screen coordinates before reading
VRAM.  Decorative star and moon tiles remain outside the explicit ground tile
range and cannot be climbed.

### Validation

- Host C syntax check passed with `TOR_PARITY_DEBUG=0`.
- Host C syntax check passed with `TOR_PARITY_DEBUG=1`.
- Pass-17 movement geometry regression checks passed.
- Reference audit still passes: all 165 movement-script bytes match the Atari
  2600 ROM at `0x0C00`.

## Pass 18: unified ledge-entry and falling-facing corrections

This pass removes the remaining split collision model for entering a hang.
Airborne hop/jump grabs already required an exposed top block and snapped the
player to a valid adjacent tile, but falling and standing-UP grabs still used
the older direct `IsSolidT()` test.  Those paths could therefore grab a block
in the middle of a column or preserve an invalid player position.

### One ledge-entry path

`TorEnterHangAtLedge()` now owns every successful transition into
`STATE_HANG`.  It:

- requires the wall block to be solid;
- requires the cell above the wall to be empty;
- requires the player's hanging cell to be empty;
- snaps X and Y to the exact tile beside the ledge;
- clears hop/script state consistently;
- starts the normal hang grace interval from zero.

Standing grabs, falling grabs, ordinary hops, and hang push-off jumps all use
this same function.  Falling beside the middle of a tall wall can no longer
attach to a non-ledge tile.

### Falling direction preservation

Landing formerly assigned plain `STATE_IDLE` before checking the side being
faced.  That discarded `STATE_RIGHT`, so a right-facing falling player always
ran the left-facing ledge test and also landed facing left.  Landing now
preserves the direction bit before any optional ledge grab.

### Hanging-body obstruction

A block settling into the player's own hanging tile is now treated as a crush.
Previously only the held block and the tile above the hands were checked, so a
valid hang could become embedded in a newly solid tile.

### SRAM cleanup

`pjump_startx[]` was left behind from the old distance-gated jump collision
code.  The leading-edge collision system no longer reads it, so the array and
its writes were removed, reclaiming eight bytes of static SRAM.

### Validation

- Pass-18 ledge-entry regression checks cover exposed, buried, body-blocked,
  left/right snap, and falling-facing cases.
- Host C syntax checks pass with `TOR_PARITY_DEBUG=0` and `1`.
- Reference audit still confirms all 165 Atari 2600 movement-script bytes at
  ROM offset `0x0C00`.

## Pass 19: original gap behavior, pause-menu tile, and grounded turn entry

### One-cell gap behavior corrected

Pass 17 added a two-pixel multiplier to each of the eight horizontal commands in
the hop script.  That made a normal hop travel sixteen pixels and land directly
on the block beyond a one-cell hole.  This was not present in the reference
movement data: the verified Atari 2600 hop contains exactly eight one-pixel
horizontal commands.

The extension and `phop_long[]` state have been removed.  A hop now travels one
tile exactly.  In the layout described by the hardware test, the player enters
the empty cell and the leading-edge collision test can grab the exposed block
on the far side.  This restores the expected drop/grab transition and reclaims
four bytes of static SRAM.

### Pause-menu tile correction

The in-game pause frame used literal ROM tile `20`.  In the current generated
tile order that index is part of the large title lettering, so the menu border
was assembled from unrelated title fragments.  The frame now uses the named
checker tile `MENU_BORDER_TILE`, derived from `FIRST_CHECKER_BEAM_TILE`, and no
longer depends on an obsolete numeric asset index.

### Grounded direction-change entry

The first two logical flip poses (`32` and `28`) map to raised-hands/airborne
artwork in the current Uzebox sprite sheet.  Both are now display-remapped to
`IDLE_SPRITE` while their verified script timing and the direction-flip command
remain unchanged.  Later turn frames still play normally, but a direction
change no longer begins with a visible airborne flail.

### Validation

- Pass 17/19 movement geometry regression passed.
- Pass 18 unified ledge-entry regression passed.
- Pass 19 gap/menu/turn static regression passed.
- The full 165-byte Atari 2600 movement table remains unchanged.

## Pass 20: pause layout, quit return, and complete grounded turn mapping

### Pause window height

The in-game pause window was four tiles high.  Its second option, `QUIT`, was
printed on the same row as the lower border.  The saved/drawn/restored region is
now eight by five tiles: a top border, three interior rows, and a distinct
bottom border.  It still uses only 40 of the 64 bytes reserved at the end of
`ram_tiles` for temporary background storage.

### Quit-to-title black screen

The `QUIT` path faded the palette completely out and jumped directly to
`TITLE_TOP`.  `TitleScreenSetup()` redrew the title VRAM but did not restore the
palette, so the game continued normally behind a permanently black display.
The main loop now latches a pending title fade-in before the jump.  After the
title has been redrawn, `FadeIn(1,0)` restores visibility and clears the latch.

### Complete direction-change artwork correction

The verified Atari flip script emits logical frames `32, 28, 29, 30, 31`.
The custom Uzebox sprite sheet does not keep those source frame meanings at the
same numeric indices: custom frames 28 through 31 are airborne/tumbling poses.
The earlier pass suppressed only logical frames 32 and 28, leaving 29 through
31 visible and therefore retaining the flail.

All five flip-script poses now map to a grounded display-only sequence:

- 32 -> idle
- 28 -> first run pose
- 29 -> second run pose
- 30 -> first run pose
- 31 -> idle

The underlying 2600 script bytes, frame cadence, movement command, and facing
flip are unchanged.

### Validation

- Pass 17/19 movement geometry regression passes.
- Pass 18 unified ledge-entry regression passes.
- Pass 20 pause/quit/turn regression passes.
- The full 165-byte Atari 2600 movement table remains unchanged.

## Pass 21: playable title gap, instant demo respawn, and edge-column ledges

### Title-screen central gap

The practice map has a two-column lava opening between columns 13 and 16.  The
blocks immediately beside it previously extended one tile too high, preventing
the intended sequence of dropping to a hang and using the verified one-tile
push-off jump to reach the opposite ledge.  Only the uppermost blocks at
columns 13 and 16 were removed.  The ledges one row below remain present, so
the gap is still two columns wide but is now traversable through the normal
hang/jump mechanic.

### Title-demo death behavior

The playable title arena is not a scored round.  `TorKillPlayer()` now detects
`GS_TITLE_SCREEN` before entering `STATE_DYING` and restores the affected
player from the spawn coordinates embedded in `practice_map`.  Script state,
climb state, AI intent, animation timing, and facing are reset immediately.
No explosion, high-score entry, round-end screen, music restart, or title-flow
transition occurs.

### Leftmost and rightmost ledges

The earlier movement clamp limited players to columns 1 through 28 even though
tile collision probes had already been made bounds-safe.  A player could appear
to contact an edge ledge for one frame, then lose the hang or be snapped away
when the movement state settled.  The valid player range is now columns 0
through 29.

Airborne ledge detection now permits:

- wall column 0 while the player hangs in column 1 facing left;
- wall column 29 while the player hangs in column 28 facing right.

Climbing may finish on top of either edge column.  Attempts to move farther
outward are rejected before a run or hop script begins, so expanding the valid
standing range does not allow off-screen movement.

### Validation

- Pass 17/19 movement geometry regression passes.
- Pass 18 unified ledge-entry regression passes.
- Pass 20 pause/quit/turn regression passes.
- Pass 21 title-demo/edge-ledges regression passes.
- The complete 165-byte Atari 2600 movement table remains unchanged.

## Pass 22: title input, menu padding, high-score entry, and setup fields

### Practice spawn and title climb-down input

Player 1's practice-map spawn moved from column 4 to column 5.  The title
screen also had a controller-sampling asymmetry: `TitleScreenUpdate()` sampled
controller 1, then `UpdatePlayers()` sampled it again before evaluating player
state.  That second sample copied the current DOWN bit into `last_pad`, erasing
the edge required by the standing climb-down action.  Controller 1 is now
sampled only once per title frame, so left- and right-facing climb-down behavior
matches normal gameplay.

### Pause menu lower padding

The pause window is now eight by six tiles.  It contains a top border, one blank
row, `BACK`, `QUIT`, one blank row, and a bottom border.  Its 48-byte saved
background still fits within the existing 64-byte `ram_tiles` scratch tail.

### Solo high-score entry

High-score qualification is checked once when the death animation finishes,
rather than rereading EEPROM every name-entry frame.  A qualifying solo run now
opens a dedicated star-field screen showing `HIGH SCORE`, `ENTER NAME`, control
instructions, and the score.  All five characters begin at `A`, and a visible
cursor marks the selected character.  Multiplayer scoring mode retains the
compact entry locations.

### Setup option field clearing

`TorPrint()` skips spaces without drawing blank tiles, so the former `"AI "`
label could not erase the third character from `HUM` or `OFF`.  Fixed-width
three-tile fields are now cleared before drawing scoring, ghost, match, and pad
type values.  Selecting AI therefore displays `AI` rather than `AIF` or `AIM`.

### Validation

- Pass 17 through Pass 22 static/geometry regressions pass.
- The complete 165-byte Atari 2600 movement table remains unchanged.

## Pass 23: hazard-aware AI, human-only title practice, and dissolve restoration

### AI response to materializing blocks

The AI previously considered only the terrain beside and beneath the player.
Visible vertical-beam targets were not represented in its route choice, so an
idle or paused CPU player could remain in a marked column until impact.  The AI
now treats the active target columns of the primary, tall, and wide vertical
beams as hazardous from the first materialization frame through the timer-zero
impact frame.  Active dissolve columns are treated the same way.

Hazard escape is evaluated before ordinary AI pause/hold logic.  The CPU first
prefers an adjacent clear column with stable support, but will enter a clear gap
rather than remain under a guaranteed lethal drop.  It commits to the selected
escape long enough to complete a turn and move.  A hanging CPU player pushes
off directly away from its held wall when its body column is threatened.  The
AI's normal route checks now also avoid moving into another active target
column and allow valid edge columns 0 and 29.

### Human-only practice-map players

AI configuration bits persist after a match.  The title map reused `pmax` and
therefore respawned those CPU slots in the practice arena.  Title setup now
computes its update range from enabled human slots only, loads the shared spawn
table, and marks every AI or disabled slot dead.  Starting a match still
recomputes `pmax` from all enabled human and AI slots, so this filter affects
only the title practice arena.  Player 1 remains the default human slot on the
first boot.

### Dissolving-column animation

The dissolve scheduler was active, but the renderer accepted only normal ground
when changing frames.  Once frame 4 was written, the tile was no longer normal
ground and every subsequent update skipped it.  The countdown also selected
frames in reverse order.  The renderer now decodes normal ground, existing
dissolve tiles, and the temporary ground-over-lava tiles used on the bottom
row, then advances through all five graphics frames from 0 to 4.

The final top-to-bottom erase sweep now cancels the saved lava-strip restore for
removed bottom-row blocks.  Without that cancellation, `RestoreLavaStrip()`
reinstated the final block after the dissolve had completed.  Dissolve and
horizontal-beam ground artwork are also left visible by the lava overlay rather
than being mistaken for plain background.

### Validation

- Pass 17 through Pass 23 static/geometry regressions pass.
- Normal and parity-debug host syntax checks pass with Uzebox stubs.
- The complete 165-byte Atari 2600 movement table remains unchanged.

## Pass 24: practice spawns, persistent lava, safer AI, and vertical-beam support

This pass addresses issues observed in a four-player emulator run.

### Practice-map spawn placement

The title-practice spawn table now places:

- player 1 at column 5, unchanged from the previous correction;
- player 2 one column left, at column 24;
- player 3 one column right and three rows lower, at column 7 / height 4;
- player 4 one row lower, at column 23 / height 2.

### Lava on result screens

Round and match result waits now continue the normal star and lava animation.
The dedicated match-winner screen rebuilds its star field and keeps the lava
strip visible instead of presenting an abruptly empty black lower edge.

`AnimateLava()` also no longer emits sequential SPI-RAM writes before opening
the write transaction.

### AI pit avoidance

A beam escape into an unsupported adjacent column is now accepted only when
that column contains real terrain before the bottom of the playfield.  An open
shaft that continues directly into lava is rejected.  Immediately supported
terrain remains preferred.

### Vertical-beam landing and transient collision

Pure animated lava and ground-under-lava were previously grouped together as
"lava."  Tall and wide vertical beams therefore stopped above empty lava,
leaving permanent blocks floating one row too high.  The landing search now
distinguishes:

- pure lava, which a falling block enters and occupies at the bottom row;
- ground composited with lava, which supports a falling block normally.

Blocks permanently placed on the bottom row update the SPI-RAM lava-restore
strip so they are not erased after the frame.

Player solidity now explicitly accepts terrain tile families only.  Vertical
beam columns and outlined materializing blocks remain non-solid until their
completion step converts them to permanent ground.

## Pass 25: bottom-gap beam commits and visible dissolve scheduling

### Columns 4 and 24–25

The normal arena deliberately has empty bottom-row shafts at column 4 and
columns 24–25.  Tall and wide vertical beams could animate an outline into
those cells, but `RestoreLavaStrip()` restored the bottom row after every video
frame.  On the timer-zero frame the old completion paths searched VRAM for the
outline rather than rendering it again.  The marker was therefore absent and
no permanent block was committed.

Primary, tall, and wide vertical beams now recalculate their landing position
when they finish, restore the beam path, and write permanent ground directly.
Tall beams commit both stacked cells from that geometry.  Completion no longer
depends on a transient outline surviving in VRAM, so bottom-row gaps can be
filled normally.

### Dissolve event startup

Hazard scheduling occurs after `AnimateLava()`.  At that point bottom-row ground
uses the ground-over-lava tile groups, but the dissolve target scan accepted
only raw ground and beam-block tiles.  It consequently found no island and
cancelled every scheduled dissolve event.

The target scan now uses the same ground-under-lava support classifier as
vertical beams.  Scheduled dissolve events can select the actual bottom island
runs and display the existing five-frame dissolve artwork before erasing the
columns.

### Validation

- Pass 17 through Pass 25 static and geometry regressions pass.
- Primary, tall, and wide completion paths all commit calculated landing cells.
- The dissolve selector recognizes ground composited with animated lava.
- The complete 165-byte Atari 2600 movement table remains unchanged.


## Pass 26: C64 flat opening arena

- Replaced the normal jagged starting map with the observed C64 opening state:
  a flat 26-column platform, two tiles high.
- All players now begin at the same elevation on top of that platform.
- Updated the bottom-gap regression to use synthetic eroded terrain, since the
  normal starting arena no longer contains the old fixed gaps.
- Pass 26 also experimented with a slower dissolve cadence; Pass 27 reverses
  that timing change after further C64 comparison.


## Pass 27: retain the flat C64 arena, restore original dissolve cadence

- Kept the two-tile-high, 26-column flat opening platform from Pass 26.
- Restored island dissolve to its previous/original schedule: first at primary
  drop 11, then every 10 primary drops.
- The earlier difficulty mismatch is now attributed to the irregular starting
  terrain rather than to dissolve frequency.
- No other hazard timing or gameplay logic changed in this correction pass.


## Pass 28: restore double-drop terrain balance and lava-layered dissolve art

Further C64 demo comparison showed that both two-block drop families leave
seven ordinary single-block drops between consecutive events.  The prior
Uzebox schedule made the horizontal pairs recur only every ten drops and made
the vertical pair mostly one-shot events.  Since dissolve removes complete
columns while primary drops usually stack on existing terrain, that missing
block input caused the arena to shrink steadily even when the player survived.

The revised schedule keeps the existing first appearances but uses an
eight-primary-drop event period:

- two-block vertical: 8, 16, 24, 32, ...;
- horizontal block pairs: 11, 19, 27, 35, ... .

There are exactly seven primary single drops between each pair of events.
The dissolve cadence remains 11, 21, 31, ... .  Tall events rotate through the
three existing storage slots; their animation completes well before a slot is
reused.

Bottom-row dissolve tiles now use the supplied transparent lava sprite frames
as an overlay.  This preserves the five-frame crumbling tile underneath while
keeping the animated lava visually continuous across the lower part of the
block.  Four fixed sprite slots immediately after the player sprites are
cleared and reused, so pause and victory loops cannot consume additional sprite
entries on every frame.


## Pass 29: high-score entry, stronger AI, and bottom dissolve/lava order

### High-score initials

The arrow below the selected character was a generic right-facing menu cursor,
not suitable artwork for name entry.  Name entry now blinks the selected
character itself.  Its timer is stored in the player's otherwise-unused name
entry frame field, so it continues blinking after gameplay/map updates freeze
at the end of a solo run.

The editor now cycles through `A`–`Z` plus a true blank.  Packed EEPROM code 63
represents that blank and decodes to tile 0 when the score table is drawn,
without colliding with symbol/number codes accepted by earlier builds.  A
new entry starts as `A` followed by four blanks, allowing one- to five-character
names without visible filler.

### Default scoring rule

`GS_SCORING` is enabled at boot.  The setup screen still toggles it normally,
but the first/default setup now matches the intended scoring game.

### AI consistency and difficulty

The AI now checks the next leading pixel during every running frame.  It stops
or reverses before the movement script carries it beyond platform support,
fixing the frequent opening walk off the left side.

At decision boundaries the AI compares up to six tiles of safe runway rather
than randomly choosing between otherwise valid directions.  Hazard escapes
prefer stable supported ground and accept unsupported columns only when a
landing is within three tiles.  Ground composited with the bottom lava strip is
recognized as real support, while dissolving or beam-struck ground is rejected.
Normal pauses are shorter, movement commitments are
slightly longer, and usable walls are considered more often.  These changes
remove several random-looking mistakes while preserving visible decision
pauses.

### Bottom-row dissolve lava overlay

The dissolve animation previously ran near the end of `UpdateMap()`, after
`AnimateLava()` had already inspected and saved the bottom row.  As a result,
the lava overlay code never saw the new dissolve tile; the frame displayed a
dry dissolve block and `RestoreLavaStrip()` then restored the earlier ground.

Existing dissolve animation now advances before `AnimateLava()`.  The lava
compositor therefore sees the actual dissolve tile, saves that frame, and adds
the supplied transparent lava sprite over it.  Newly scheduled dissolve events
begin advancing on the following frame, which does not change their drop-count
cadence.

## Pass 30: Atari 2600 title MIDI reference

- Extracted the Atari 2600 title jingle from the NTSC demo ROM at file offset
  `0x18F7`. The 85 two-frame steps produce a 170-frame (2.833 second) tune.
- Added a faithful Type-0 reference MIDI and an Uzebox build copy containing
  note-on events only. The build MIDI uses two channels, 22 note triggers, a
  60 Hz timing grid, and no note-off events.
- Added a reproducible standard-library extraction tool and per-step CSV audit.
- The Atari ROM is required only to reproduce the extraction and is not included
  in the project archive.


## Pass 31: hang push-off collision against non-grabbable walls

The falling-block outline itself is intentionally non-solid so a hanging player
still has time to react before the block finishes materializing.  The inside-wall
failure was instead caused by the verified jump script having no side-wall
collision after leaving the ledge.

A hang push-off now validates the immediate destination before starting:

- open space remains valid;
- an immediately adjacent exposed ledge remains valid and may be grabbed after
  the first visible jump frame;
- a solid tile buried in a taller wall rejects the push-off, leaving DOWN as the
  valid escape.

Hop and jump scripts also probe their leading side every movement step.  An
exposed ledge is still handled by the normal ledge-grab function first.  If the
contacted tile is solid but not a valid ledge, the last horizontal movement is
undone, the script stops, and the player transitions to falling rather than
remaining embedded inside terrain.


## Pass 32: user title MIDI and collision-free patch allocation

The user-authored `data/midi/title.mid` now drives the title screen through
`StartSong(mus_title)`. Its wave voice selects patch 6 and its four channel-3
percussion notes select patches 7 through 10. Both the uncompressed and
compressed include files were regenerated with the official Uzebox
`midiconv`/`mconvert` tools.

The complete patch table is partitioned by purpose:

- level music: patches 0 through 5 (three wave, three noise);
- title music: patches 6 through 10 (one wave, four noise);
- menu movement/adjustment: patches 11 and 12;
- gameplay and legacy SFX: patches 13 and above.

All active title/setup menu calls use the named menu-patch constants. They no
longer trigger the sustained level-music patches 1 and 2.


## Pass 33: VSYNC SPI-RAM ADPCM with runtime MIDI fallback

There is now one `AUDIO_MODE=AUTO` binary. It always uses the stock
double-buffered VSYNC mixer and always contains the compressed `mus_title` and
`mus_level` flash songs.

At runtime, the title and level paths first try to copy their sector-padded
ADPCM resource from `TOWERUBL.DAT` into SPI RAM. A foreground decoder then adds
one 262-sample block to the inactive VSYNC bank per frame. The title stream uses
dconvert's two-bit precedent-scaling codec for intro, title, level, and menu
effects.

If SD initialization, resource lookup, or SPI-RAM initialization fails, the
same wrappers start the corresponding flash MIDI song instead. The DA logo
animation and intro ADPCM are skipped when their storage resources are absent.
Lava-strip restoration falls back to a 30-byte SRAM array so the match can
continue without SPI RAM.

`bark_pcm` and `quack_pcm` remain outside the build: neither symbol is
referenced, and all patch-table PCM pointers are `NULL`.


## Pass 34: escape-path seeding and robust high scores

Primary rubble normally continues to choose an existing island column, which
keeps the tower growing upward. Every fourth completed primary drop now first
checks the bottom row for an internal lava gap wider than the two-tile
hang-jump limit. If one exists, the next block is forced near the midpoint of
the widest gap, avoiding columns already owned by another active drop. Repeated
seeds split every long gap into spans of at most two tiles while leaving
three-quarters of primary drops on the prior vertical-growth path.

The high-score path now rejects erased six-byte `0xFF` slots and invalid packed
font codes in addition to checking descending scores. Corrected defaults use
zero-based A–Z codes rather than masked ASCII, and they are displayed for the
current session even when an unformatted/full EEPROM cannot accept the repair
write.

Mode 3 VRAM addresses ROM tile zero as `RAM_TILES_COUNT`. High-score spaces and
the hidden half of the blinking editor therefore use that value instead of RAM
tile zero.

`data/patches.inc` is the latest supplied revision, including the updated level
wave choices and longer menu-adjust envelope.


## Pass 35: level-first ADPCM cache and hidden match load

After the optional animated intro, SPI RAM receives the complete 247-sector
level stream first and the 127-sector title stream second at the same byte-zero
address. The title therefore replaces only the first 64 level sectors; the
remaining 120 sectors stay resident.

On a confirmed local-game start, the screen completes `FadeOut(1,1)` before SD
access. The loader restores the first 64 level sectors from `map.raw`, leaves
the resident tail untouched, prepares the game map and stars, and only then
starts `FadeIn(1,0)`. `LocalGameSetup()` no longer starts its own exit fade-in,
which had exposed the setup screen during the blocking copy.

The intro now prepares the title cache without starting its decoder.
`TitleScreenSetup()` is the sole initial title start, and a same-song setup
re-entry leaves active ADPCM playback at its current position. Missing SD, a
missing/corrupt resource file, or missing SPI RAM still selects the existing
flash MIDI fallback, and the VSYNC mixer remains the only mixer build.


## Pass 36: bot-match menu, gameplay-free EEPROM, and clean audio loops

Physical controller 1 now has a separate raw START-edge latch while player slot
1 is AI. The AI still owns `pad[0]` for movement, but the physical controller
can open and operate the normal BACK/QUIT menu, including during an all-bot
match. Its state is armed after setup so the START press used to begin a match
cannot immediately reopen the menu.

The full 30-byte high-score payload plus its EEPROM ID is loaded and validated
once before the boot intro. Score qualification, name insertion, and all five
game-over rows operate only on this SRAM copy. Name confirmation marks the
table dirty without writing. The dirty block is persisted only after gameplay
has ended, `FadeOut(1,1)` has completed, both music engines are stopped, and
two VSYNCs have replaced the old ADPCM banks. There are no EEPROM calls in
`UpdatePlayers()`, `HighScore()`, `RoundEnd()`, or the active match loop.

The level PCM source begins with about 400 silent samples. Its dconvert stream
returns to the exact two-bit decoder reset state after encoded byte 100, so
level playback now starts and loops from that address while retaining the
original encoded resource. This removes the silence that was hidden by the
first level fade but exposed at subsequent loop seams.

Every new ADPCM selection also waits for the stock mixer to produce one clean
inactive bank while ADPCM is stopped, then primes that bank before the next
frame. Together with moving EEPROM writes outside gameplay, this prevents stale
or underfilled gameplay banks from contaminating title playback after a solo
death.
