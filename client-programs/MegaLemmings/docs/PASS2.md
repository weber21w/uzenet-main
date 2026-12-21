# Pass 2 - live destructive skills

Pass 2 proves the central terrain-mutation path by adding Digger and Basher.
Both skills alter the two SPI-RAM representations together:

- row-major 512x128 4bpp visual terrain
- column-major 512x128 1bpp solidity

## Batched erase masks

`World_EraseMask()` accepts a mask up to eight pixels wide. For each affected
visual row it performs one small contiguous read/modify/write. For each affected
collision column it performs one 16-byte read and, only when something changed,
one 16-byte write. It never issues a separate SPI transaction for every pixel.

This is important for future skills. Miner and Bomber can reuse the same path
with different masks, and steel protection can be inserted into the same
column loop without changing creature logic.

## Digger

The Pass-2 digger removes a seven-pixel-wide row beneath its feet each 15 Hz
physics tick and moves down one pixel. If the next row is air, it becomes a
faller. The demo contains a genuine underground pocket so a digger can break
through a floor into empty space.

## Basher

The basher removes a small body-height volume ahead of its facing direction.
It advances while terrain is being removed, follows shallow downward contours,
and becomes a walker when the next shovel volume contains no earth.

The demo now has a narrow wall at X=120..125. Untouched walkers turn around at
it; a basher opens a permanent tunnel and following creatures use the modified
collision map immediately.

## Input/UI

The upper-right boxes are the current two-skill toolbar:

- left: Digger
- right: Basher

The yellow border is the currently selected skill. LMB on a box selects it;
LMB on a nearby creature selects that creature and immediately attempts to
assign the active skill. B cycles the active skill. Invalid assignments (for
example assigning a digger to a faller) are ignored.

## Restart

Start now restores terrain as well as creature state. `Game_HandleInput()`
requests a world rebuild; `main.c` performs the 40 KB SPI rewrite under
`displayReserveSpi()` so the video core cannot observe a partially rebuilt
level.

## Validation

The host test checks:

- original overhang/cave geometry
- the new underground pocket and bash wall
- Digger clearing matching pixels in both visual and collision data
- a Digger breaking through into the pocket and becoming a faller
- Basher opening the wall while the normal 20-creature simulation continues
- all followers traversing the permanent tunnel to the exit
- skill cycling and restart-world request state
- camera clamp/even-X alignment
