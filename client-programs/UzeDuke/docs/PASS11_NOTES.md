# Pass 11 — Y-shear weapon pitch

Pass 11 keeps screen-space Y-shear for rendering, but derives a deterministic
vertical firing slope from the same shear value. No full pitch transform or
pixel Z-buffer is added.

## Aim mapping

The Mode-23 projection uses a 64-pixel horizontal focal length and the existing
4/5 vertical correction. For a look shear in quarter pixels (`pitch_q4`), the
8.8 prescaled Z change over a horizontal WAD distance `d` is:

```text
dz88 = d * pitch_q4 * 5 / 32
```

A shot on this slope projects back through the sheared screen center (subject
only to integer rounding). Mouse Y and keyboard Up/Down therefore move both the
view and the weapon aim together.

## Super shotgun

- Nine deterministic pellets retain the horizontal spread.
- A small deterministic vertical pellet spread is centered on the current look
  pitch.
- Player hit testing evaluates pellet Z at the target's XY intersection.
- Wall crossings test the pellet Z against the actual two-sided portal opening.
- Long rays also test flat floors and ceilings; impact puffs use fractional Z so
  nearby puffs remain visually aligned with the aim point.

## Rockets and plasma

Projectile records now retain 8.8 Z plus their launch pitch. Each 60-Hz tick:

- XY advances at the existing weapon speed;
- Z advances from the stored pitch;
- crossed segs block only when the projectile is outside the portal's vertical
  opening;
- floor and ceiling hits terminate the projectile;
- direct player hits interpolate Z along that tick's motion segment.

This allows shots through windows/open doors while correctly striking sills,
upper walls, floors and ceilings.

## Link synchronization

The gameplay packet remains exactly 8 bytes at 9600 baud. No continuous remote
look angle is needed for deterministic gameplay; only the pitch on a FIRE frame
matters.

Packet byte 6 already contains one ACK-valid bit plus seven sideband bits:

- non-FIRE frame: sideband is the existing chat byte;
- FIRE frame: sideband is signed 7-bit `pitch_q4` (-64..+63).

Chat bytes simply remain queued while a FIRE frame uses the sideband. The input
ring stores the sideband beside its frame, so shot pitch is replayed/retried with
the same deterministic input frame.

## Bot

The lightweight bot now derives a vertical pitch toward the opponent's body
center when line-of-sight is available. It still makes decisions at 15 Hz and
uses the same SSG/rocket/plasma simulation as a human/link player.

## Validation

- strict host compile of `DoomWireframe.c` for E1M1, E1M3, MAP01 and MAP07;
- strict host compile of `SerialLink.c` with chat enabled;
- Y-shear center-ray projection test across multiple depths/look values;
- synthetic portal-height shot test;
- vertical player hit/miss test;
- signed 7-bit pitch sideband round-trip for every value -64..+63;
- packet remains 8 bytes.

`avr-gcc` is still unavailable in this environment, so final target flash/SRAM
and hardware timing remain authoritative.
