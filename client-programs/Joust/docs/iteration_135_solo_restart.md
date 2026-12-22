# Solo UzeNet game-over restart

An online room with PlayerCount == 0 (one occupied seat) now starts a fresh
run after the existing game-over delay. This applies when all lives are
exhausted, not when a reserve life is lost. The existing new-game initializer
restores wave 1, lives, platforms and enemies, and clears the score. The score
is recorded before clearing it. Difficulty is retained.

The UART endpoint and network frame counter are preserved, so the player
does not reconnect and another console can still join. With two occupied
seats, individual deaths and re-entry keep the current wave; the existing
two-player game-over behavior is unchanged. Local games are unchanged.

Compatibility build 7 isolates this changed deterministic behavior from the
published build 6. Version remains v1 development. The build uses 61,418
flash bytes, 49 RAM tiles and 244 bytes of stack space. Replacing the title
selection modulo with a bounded wrap removes division code and pays for
the new game-over branch without reducing RAM tiles.

Regression: tools/check_joust_room.py --solo-restart-test --reentry-test
--sample-audio. It tests the last remaining life without resetting, injects
solo game over on wave 5, checks wave 1/lives/score after the normal delay,
then admits a second console into the same room. It also exhausts/re-enters
each seat in a two-player game and asserts that the wave is not reset.
Both consoles' complete game state is compared throughout paired play,
with UART timing/error checks and a 48-byte stack guard.

This change is built locally, not published. No shared firmware changes.

Result: passed 105 matched states, solo restart and subsequent late join, both-seat
re-entry without resetting the wave, intact stack guard and zero UART errors.
ROM SHA256: 68bcca5981cb386960357b3d48d3d7c63c079ea06cdb5d15566bfde800b4831b.

