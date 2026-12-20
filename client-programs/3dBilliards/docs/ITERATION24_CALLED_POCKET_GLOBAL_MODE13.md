# Iteration 24 — called pockets and global Mode 13

## Kernel integration

The project-local `videoMode13/` copy has been removed. The Makefile now
compiles against `../../../kernel/videoMode13`, allowing the game to use the
non-scrolling repair after it has been merged into the user's local/global
Uzebox tree.

The Mode 13 source files are explicit Makefile prerequisites, so updating the
video mode invalidates and rebuilds the relevant kernel objects.

## Called-pocket rule flow

A player is considered "on the 8" when their group is assigned and no balls
from that group remain on the table. Before every shot in that condition, the
game requires one of six pockets to be selected.

The physics pocket indices remain unchanged:

- 0: top-left
- 1: top-right
- 2: top-middle
- 3: bottom-middle
- 4: bottom-left
- 5: bottom-right

The user-facing selector cycles clockwise in physical table order rather than
numeric index order.

At turn resolution, the 8-ball's recorded `drop_pk` is compared with the
selected pocket. A correct call wins only when no other foul occurred. A wrong
or missing call awards the rack to the opponent.

## Regression coverage

`tools/test_iter24_called_pocket.c` verifies:

- clockwise selector ordering and wraparound
- a correct called pocket wins
- a wrong called pocket loses
- an uncalled 8-ball loses
