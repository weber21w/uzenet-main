# Iteration 28 — break choices and 8-ball respotting

The previous rule path handled every pocketed 8-ball after the break branch,
which made an 8-ball on the opening break fall through to `FOUL_EIGHT_EARLY`.
The illegal-break menu also granted unrestricted ball in hand and reracked for
player one instead of preserving the incoming player's right to break.

This iteration adds four explicit break-choice outcomes:

- illegal break accepted with balls in position
- clean 8-ball on break
- 8-ball plus scratch
- 8-ball plus another break foul

`RespotEight()` places the ball on the foot spot when clear. If occupied, it
searches the long string toward the foot rail and then toward the head rail,
without moving an interfering ball. Reracking preserves the player who owns the
next break.

Regression coverage is in `tools/test_iter28_break_options.c`.
