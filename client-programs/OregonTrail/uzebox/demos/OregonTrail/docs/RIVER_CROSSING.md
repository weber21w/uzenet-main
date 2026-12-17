# Oregon Trail river systems

There are **two different river systems** on the original disks.

## Normal landmark crossings

Kansas River, Big Blue River, Green River, and Snake River use:

- `RIVER.LIB` — conditions, choices, ferry/guide logic, probabilities and losses;
- `CROSS.LIB` — the animated crossing presentation;
- `RIVER.IMA` — crossing-scene artwork.

The original `RC()` table lives in `VAR.BIN`.  Applesoft stores the first
subscript fastest, so the recovered rows are:

| Crossing | base depth | width | speed | RB | optional method |
|---|---:|---:|---:|---:|---:|
| Kansas River | 1.0 | 600 | 3 | 0 | ferry |
| Big Blue River | 1.0 | 220 | 2 | 1 | none |
| Green River | 20.0 | 400 | 5 | 2 | ferry |
| Snake River | 6.0 | 1000 | 7 | 2 | Shoshoni guide |

`RIVER.LIB` computes current conditions as:

- `depth = base_depth + AR * 2`
- `width = base_width + 15 * AR`
- `speed = base_speed + AR`

where `AR` is the rolling rain/water-state variable maintained by the daily
simulation.

The crossing routines can lose supplies, oxen, and party members.  Ford,
float, ferry, and guide paths use different probabilities.  Waiting one day
returns to the condition menu after running one daily simulation step.

## Columbia River rafting

This is a completely separate end-game program: `FLOAT`.

It loads `RIVER.PCK`, `ORSPRITE.IMA`, and `DALLESUTIL.OBJ`, lets the player steer
a raft with the arrow keys, spawns rocks, checks collisions, and can destroy
supplies/oxen/party members.  It is not the code used for Kansas/Big Blue/Green/
Snake crossings.
