# Pass 223 — NES-faithful car physics, surfaces and walls

## What drives the car

`car_physics.c` is a line-by-line port of the R.C. Pro-Am (Rev A) player
motion chain from `disasm/traditional/rcproam_rev_a.asm`:

| NES routine | Port |
|---|---|
| `ReadControllers_9E30` steering ramp (+1,+2,+1,+2… into a 16-step phase) | steering phase |
| `PlayerCar_UpdateSpeed_B81C` (class×engine target, slip penalty, accel coef, coast −2) | `update_speed` |
| `PlayerSteering_UpdateImpulse_B8ED`, `CarHeading_ApplySteeringAndKick_B90A` | heading |
| `PlayerCar_SlipSetup_B6FE` + `CarSlip_UpdateCore_B731` (the powerslide) | `update_slip`, byte-exact carries |
| `CarMotion_BuildForwardVector_B948` / `AddPolarVector_B95D` (FC00 table, quirks kept) | `add_polar` |
| `CarRecoil_ApplyVector_B92A`, `CarPosition_Integrate_B7A0` | integrate |
| `TrackCollision_ResolveImpact_A247`, `HardImpact_A2F9` (glancing kick/brake vs recoil) | `resolve_impact` |

Same tables (FC00 vectors, tire B8C5, accel B8CA, top speed B8CF), same
8.8 speed, 8-bit heading (0=+Y, clockwise), signed lateral slip.

**Verified bit-exact**: `tools/nes_equiv` rebuilds the original ROM from the
disassembly (sha256 matches Rev A), runs the real 6502 routines in a small
interpreter and the C port on the same inputs. 9,000 frames of random
driving across 6 class/upgrade setups (slip up to ±46, speeds to 102, recoil
injections) and 3,000 wall-impact cases (322 hard impacts): 0 mismatches.

## What is new

* **Scale**: NES world units → track pixels via `RCP_MOTION_SCALE` 11/16
  (our road is ~0.7 px per NES unit). Tune in `car_physics.h`.
* **Surfaces** (`tools/build_track_surface.py` → `assets/track_surface.c`):
  each track tile carries four 4×4-px codes (road, kerb, sand, grass, wall),
  390 bytes of flash. Auto-classified from colour + neighbourhood; hand
  fixes go in `assets/track_surface_overrides.csv`. Preview:
  `assets/track_surface_preview.png`.
* **Left/right sampling**: two probes ~6 px either side of the car each frame.
  Per side, off-road surfaces cut target speed, scale slip decay (grip), add
  drag, and the slower side pulls the nose toward it (`surf_param[]`).
* **Walls**: centre + side probes; a move may not increase wall overlap
  (axis-separated, half-step integration so fast cars can't tunnel). A
  blocked axis becomes the NES Vertical/HorizontalBoundary contact
  (angle 0x80/0x40, side from direction) and goes through the original
  ResolveImpact: glancing scrape (kick + speed shave) or hard recoil.
* **Game loop**: player = car 0 (red) from pole; B = gas, Left/Right steer,
  START = back to grid. The camera follows. Cars 1–3 are parked on the grid
  (no AI or car-to-car collision yet). The skid sound fires when |slip| ≥ 0x18
  (the NES rule); a hard hit plays the long skid.
* `RcpCarUpdate(car, setup, input, frame)` takes pad-style inputs, so AI
  opponents can drive through exactly the same physics.

## Measured

* Physics ≈ 2.5k cycles per car per frame (surface lookups ~1.1k). With the
  player driving: 0 dropped frames in 600; ~49k cycles/frame still idle.
* Sync exact (all lines 1820 clocks) during driving.
* Flash text 58.7 KB. **Flash is now the tightest resource** (~2.7 KB below
  the 60 KB bootloader limit). The 16 KB track map (`rcproam_track_map`) is
  the obvious thing to move out of flash next.

## Also generated (for the AI pass)

`tools/build_track_centerline.py` → `assets/track_centerline.csv`: 237
waypoints at 24 px spacing around the loop from the pole, race direction
(preview `assets/track_centerline_preview.png`). Not linked yet.

## Known gaps

* Cars partly off the 224×192 view are not drawn (no sprite clipping).
* Parked cars are not solid; no car-to-car collision yet (NES
  `CarCollision_UpdateAllPairs_AECF` is the next port target).
* The NES temporary launch boost (`$72`) is not modelled.
