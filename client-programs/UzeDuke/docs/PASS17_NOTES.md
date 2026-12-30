# Pass 17 — smooth death camera and bot skills

## Death camera

- Death remains manual-respawn.
- Corpse view stays at the death XY and tracks the killer.
- Killer tracking step reduced from 16/1024 turn per game tick to 8/1024.
- Death eye collapse length increased from 36 to 120 legacy 60-Hz units (~2 s).
- Camera eye Z is now signed 8.8, so the sink and normal jump/fall camera use fractional Z.
- A player killed while airborne is placed on the current sector/lift floor before the camera collapse.
- Mouse pitch is ignored while dead and Y-shear recenters.

## Bot skills

The title keeps BOT/LINK as the primary UP/DOWN selection. LEFT/RIGHT changes bot skill only while BOT is selected. Default is NORMAL.

| Skill | Move | Turn | LOS reaction | Decision rate | Aim/firing |
|---|---:|---:|---:|---:|---|
| EASY | 75% | ~50% | ~0.5 s | 7.5 Hz | larger yaw/pitch error; ~50% fire decisions |
| NORMAL | 87.5% | ~75% | ~0.23 s | 10 Hz | moderate error; ~75% fire decisions |
| HARD | 100% | 100% | ~0.07 s | 15 Hz | small error; fires whenever aligned |

No skill changes health, ammo, weapon damage, projectile speed, collision, or pickup rules.
