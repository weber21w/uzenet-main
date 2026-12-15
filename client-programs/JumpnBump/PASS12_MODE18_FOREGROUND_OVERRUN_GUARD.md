# Pass 12 - Mode 18 foreground overrun guard

Pass 11 established a coherent active raster: the 240x176 arena, 16-line HUD,
background and rabbit sprites all render correctly before the recurring crash.
That failure signature matches the later R.C. Pro-Am Mode-18 Pass 195 failure:
the first frame, built while the renderer is disabled, survives; runtime
`M18ProcessSprites()` then rebuilds the single RAM-tile/hot-row scratch set while
performing SPI-RAM map-ID reads. If preparation reaches the next active field,
the renderer can consume a half-written descriptor or collide with foreground
SPI and the program loses sync/resets.

The normal Jump'n'Bump build now enables `M18_LOADING_RASTER=1` with
`M18_LOADING_LINES=192`. Immediately after the fresh-VSync synchronization, the
SPI-free raster gate is raised around the complete `jnb_commit_render_state_m18()`
operation and lowered only after `M18PrepareCamera()` + `M18ProcessSprites()`
have published a complete frame.

If preparation finishes inside blanking, the guard is never visible. If it
overruns, the following field is intentionally rendered as a black, SPI-free
192-line field instead of touching the scratch state mid-rebuild. The next
complete gameplay field then resumes normally. This is the same containment
strategy used by the proven Mode-18 recovery branch.

No playfield geometry, HUD geometry, collision data, sprite art, or camera math
is changed in this pass.
