# Pass 18 — armor, blinking visibility helpers, and Doom step-height correction

## Armor

The WAD generators now import THING 2018 (green armor) and 2019 (blue
megaarmor) alongside the existing weapon/ammo/health subset.

- Green armor: 100 points, one-third damage absorption.
- Blue megaarmor: 200 points, one-half damage absorption.
- The HUD adds `A###` beneath health and current-weapon ammo.
- The monochrome pickup glyph is a shield; megaarmor adds an inner cross.
- Armor uses two bytes per player (`armor`, `armor_type`).

Imported armor counts/positions come from the source WADs:

- E1M1: 2 armor pickups; 20 total supported pickups.
- E1M3: 4 armor pickups; 61 total.
- MAP01: 1 armor pickup; 17 total.
- MAP07: no armor pickup; 43 total.

## Crosshair and opponent flicker

`render_phase` advances only after `ArduboyDisplay()`. The five-pixel center
crosshair and remote-player outline therefore alternate on/off with presented
frames, independent of the fixed 30-Hz simulation. This makes coincident white
lines visible without changing world rendering/occlusion state.

Build toggles:

```sh
make MAP=E1M1 CROSSHAIR=0
make MAP=E1M1 ENEMY_FLICKER=0
```

## E1M1 zig-zag nukage step

The intended automatic step is 24 WAD units. Renderer Z uses the same 0.15
aspect scale as projection:

```
round(24 * 6 / (8 * 5)) = round(3.6) = 4
```

The old constant was 3, so legal 24-unit boundaries could become walls from the
low side. E1M1's WAD contains damaging-sector boundaries with exactly this
24-unit rise. `DOOM_MAX_STEP_PS` is now 4. A 32-WAD rise maps to 5 and remains
non-stepable, preserving jump-only taller ledges such as the courtyard window.

The existing radius-overlap escape rule is retained for falls: tangent or
separating movement is allowed if the circle already overlaps the ledge, while
motion deeper into it remains blocked.

## Validation

- All four map headers regenerated deterministically from the recovered
  shareware DOOM1.WAD / supplied Doom II WAD.
- Strict host C compile passes for E1M1, E1M3, MAP01 and MAP07.
- Strict-alias host compile for SerialLink remains clean.
- Static regression checks cover armor absorption, map armor counts, frame-phase
  blinking, and 24-vs-32-WAD step conversion.
- AVR link/size and hardware visibility remain to be tested with the normal
  Uzebox toolchain.
