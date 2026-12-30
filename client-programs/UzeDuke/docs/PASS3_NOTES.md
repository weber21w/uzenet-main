# Pass 3 engineering notes — strafing and portal hidden-line removal

## Controls

`BTN_SL` strafes left and `BTN_SR` strafes right. The strafe vector is the
forward vector rotated 90 degrees: `(-sin(angle), cos(angle))`. Movement still
uses the same solid-edge collision/sliding path. Forward+strafe is scaled by
181/256 to avoid the usual sqrt(2) diagonal speed boost.

At the E1M1 spawn heading (+Y), host checks produce:

- left strafe: X 1056 -> 1051, Y unchanged;
- right strafe: X 1056 -> 1061, Y unchanged.

## Visibility representation

Pass 2 stored only `column_blocked[128]`. Pass 3 stores:

- `clip_top[128]`
- `clip_bottom[128]`

A column is open while top <= bottom. Solid geometry closes the entire column.
A portal tightens the aperture with:

- top = max(front-ceiling screen Y, back-ceiling screen Y)
- bottom = min(front-floor screen Y, back-floor screen Y)

Because screen Y increases downward, these select the lower ceiling and higher
floor respectively.

The BSP remains front-to-back, so when a seg is processed the aperture already
contains all nearer occluders. Wall-edge lines are clipped/drawn first; then the
portal aperture is tightened for geometry behind it.

## Cost

Visibility RAM rises by only 128 bytes versus Pass 2 (256 bytes total instead of
128). There is no depth framebuffer. The column walkers use a one-time integer
slope setup and then additions/comparisons across at most 128 columns.

The hidden-line stage also reduces work handed to Mode 23's Bresenham routine:
spawn line calls fall from 95 to 67.

A 336-view host sweep completed without renderer failures. Line-call statistics:

- minimum: 0 (some sweep points intentionally lie outside useful map views)
- maximum: 207
- average: 55.6

Pass 2 on the same sweep averaged 78.9 line calls and peaked at 250.

## Reference comparison

At spawn the exact source fixture contains 71 clipped line fragments and 814
lit raster pixels.

Pass 2:

- 1257 lit pixels
- 819 pixel disagreements
- 631 excess pixels
- 188 missing pixels

Pass 3:

- 804 lit pixels
- 346 pixel disagreements
- 168 excess pixels
- 178 missing pixels

The large reduction in excess pixels is the intended hidden-line improvement.
The remaining mismatch is mainly projection/rounding plus the simplified
per-column aperture representation versus the source trapezoid span pool.
