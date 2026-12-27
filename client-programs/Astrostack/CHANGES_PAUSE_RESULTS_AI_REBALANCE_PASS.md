# Astrostack pause/results/AI rebalance pass

## Round-result presentation

- Replaced the shared center-screen VICTORY/DEFEAT banner with per-well results.
- The winning well displays `WINNER` centered across its 12-tile width.
- The losing well displays centered two-line `TRY` / `AGAIN` text.
- Result text is not drawn until the losing skull animation has completed, preventing it from erasing or fighting that animation.
- Removed the explicit press-START prompt; START still advances to the next round or returns to the title after a completed match.

## Pause menu

- START during active gameplay now opens a centered pause overlay.
- The menu contains `CONTINUE` and `QUIT`.
- Fixed the previous same-frame input bug where the START edge that opened the menu could also immediately select the first option and close it.
- START confirms the highlighted option.
- B resumes gameplay directly.
- Continuing redraws the complete playfield to restore anything covered by the overlay.

START retains its state-specific behavior outside active play:

- READY: starts the countdown.
- Round result: advances to the next round or title.
- Active gameplay: opens the pause menu.

## HUD cleanup

- Removed static `P1` and `P2` labels from the wells.
- Chain counters, round-win counters, and optional netplay status indicators remain.

## CPU difficulty rebalance

Expert remains the full two-ply AI. The other three tiers have each been shifted down:

- Easy: slower movement and chooses from the lower half of the top-four immediate candidates.
- Normal: slower movement and normally chooses the second-best immediate candidate.
- Hard: slower movement and chooses the best immediate one-ply candidate.
- Expert: unchanged full top-four two-ply refinement and fastest movement.

Difficulty indices are now Easy 0, Normal 2, Hard 5, Expert 8.

## Validation

- Display bounds validation passes.
- Audio patch validation passes.
- AI validation passes, including 10,000 randomized gravity-equivalence trials.
- Runtime validation now checks per-well results, result-animation ordering, P1/P2 removal, pause menu labels, and the START open/confirm separation.
