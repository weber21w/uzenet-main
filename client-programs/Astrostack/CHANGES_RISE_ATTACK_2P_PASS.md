# Astrostack rising-row, attack-meter, and local-2P pass

## Score-safe bottom-rise rows

- Restored the full anti-score selection rule for blocks introduced from the bottom.
- Each candidate color is rejected when it matches the nearest colored scoring marker:
  - anywhere above its column; or
  - anywhere to the left in the new row, even when stars, garbage, or dynamite separate the markers.
- Added a complete score-only board check before accepting a generated row. If a candidate row could create a horizontal or vertical score, the observed weighted stream advances and the row is generated again.
- The old bottom row is cleared before generation and excluded from the upward marker scan, preventing stale cells from biasing the replacement row.
- The observed `garbage_pile` weighting remains active, including dynamite and star weighting.
- Each well retains its persistent bottom-rise PRNG state, so rows do not restart from the same pattern.

## Garbage attacks

- Retained the existing cumulative attack/cancellation system.
- A completed chain sends `chain - 1` rise lines:
  - chain 1: no attack;
  - chain 2: one line;
  - chain 5: four lines.
- Incoming pressure is cancelled first by the player's own attack before additional lines are queued for the opponent.
- Added validation for attack accumulation, cancellation, and receiver consumption.

## Incoming-garbage indicator

- Added one vertical meter for each well in the two-tile center channel provided by extended 32-tile Mode 3.
- One garbage pip represents one queued incoming rise line.
- When the queue exceeds the visible 12-line meter, the top pip becomes dynamite as an overflow marker.
- The meter is redrawn with the normal gameplay HUD, so attack creation, cancellation, and line consumption are visible.

## Local two-player controls

- Local VERSUS now explicitly maps:
  - left well to physical controller port P1 (`ReadJoypad(0)`);
  - right well to physical controller port P2 (`ReadJoypad(1)`).
- Removed the controller auto-detection gate from the VERSUS menu. This avoids rejecting valid second controllers in emulators or adapters whose detection bits are incomplete.
- Single-player and Uzenet retain separate CPU and remote input sources.

## Validation

`make validate` now also runs `validate_attack_2p.py` and passes:

- score-safe observed bottom-rise generation;
- stale-bottom exclusion;
- cumulative chain attack/cancellation behavior;
- center-channel incoming meters;
- explicit P1/P2 port mapping;
- all previous display, audio, AI, random-sequence, pause, and runtime checks.
