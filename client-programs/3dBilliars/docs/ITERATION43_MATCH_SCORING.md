# Iteration 43: race scoring and alternating breakers

This iteration turns each rack into part of a complete match rather than
immediately resetting all progress after the 8-ball is resolved.

## Race selection

The title screen now offers race-to 1, 3, or 5. Use Up/Down before starting the
match. The selected race length remains in effect until changed on the title
screen.

CPU-enabled builds continue to use Left/Right for the one-player/two-player
mode selector, leaving Up/Down dedicated to race length.

## Rack score

The compact score appears on the live HUD as `0V0`; `V` is used because the
existing Mode 13 font contains letters and digits but no hyphen glyph. The
rack-over screen shows the current score and distinguishes:

- rack win, followed by `START NEXT RACK`
- match win, followed by `START NEW MATCH`

The rack score is reset only when a new match begins.

## Break order

Normal completed racks alternate the breaker between Player 1 and Player 2.
A rules-driven rerack during an illegal-break or 8-ball-on-break choice keeps
the explicitly selected current breaker and does not consume the next normal
breaker slot.

## Cost

Persistent SRAM increases by five bytes:

- two rack-win counters
- race selector
- next-breaker bit value
- match-state flags

No additional screen buffer, sprite data, RAM tiles, or table graphics are
allocated.
