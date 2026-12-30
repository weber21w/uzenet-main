# Pass 4 engineering notes — paced simulation and usable doors

## Why speed varied

Pass 3 updated movement once per completed render. Its renderer has intentionally
variable cost: BSP depth, number of visible portal columns, and the number of
Mode 23 line runs all change with viewpoint. Therefore rendered FPS also changed
player speed.

Pass 4 uses `GetVsyncCounter()` as a 60 Hz time source. A rendered frame receives
`ticks = current_vsync - previous_frame_start`, capped at six. Turning and
movement multiply their old one-tick step by `ticks`.

`DOOM_FRAME_TICKS` provides an absolute presentation floor. Default 2 targets
30 Hz. The loop always performs at least one `WaitVsync(1)` after `Display()` to
honor the Mode 23 pointer-flip lifetime, then waits additional VSYNCs only when
needed to reach the target cadence.

## Door data

The generator discovers the four E1M1 ceiling movers:

| door id | sector | floor/closed PS | open PS |
|---:|---:|---:|---:|
| 0 | 4  | 0  | 10 |
| 1 | 68 | -4 | 6  |
| 2 | 76 | -4 | 6  |
| 3 | 81 | -4 | 6  |

The open height is the lowest neighboring ceiling minus four WAD units, then
converted with the same source prescale as the static renderer.

Each `DoomSeg` gets one `door_roles` byte: low nibble = front door id + 1, high
nibble = back door id + 1. Zero means no door. This costs 649 bytes of flash but
makes the hot render lookup constant-time.

Two-sided door segs re-derive SOLID at runtime from the current heights. One-sided
jambs remain permanently solid.

`DoomCollisionEdge` gained one byte containing the door id or `0xff`. Exactly
eight of the 321 collision edges are dynamic door faces. They remain blocking
until door clearance reaches `DOOM_PLAYER_HEIGHT_PS`.

## Door state

RAM cost is small: four signed 8.8 ceiling positions plus four state bytes and
four timers (16 bytes total).

States are CLOSED, OPENING, OPEN, CLOSING. Speed is 96/256 prescaled-height units
per VSYNC tick. Open dwell is 120 ticks (~2 seconds).

Use detection scans only the eight real E1M1 door-special linedefs on an `A`
button edge. It checks the trigger midpoint against a 96-WAD radius and rejects
triggers behind the player's forward vector. This work is not in the per-frame
render hot path.

## Collision fix

The previous segment intersection test considered a movement segment collinear
with a wall to be a hit even if the actual finite wall segment was far away.
When `old_side == 0`, movement is now allowed; this preserves the original
intent of permitting movement away from a quantized wall and fixes the
collinear false positive.
