# Iteration 20 status

Focus: player-control skid edge cases and movement exactness audit.

Added / changed:

- Audited `ProcessPlayerInput`, `ApplyFlapPhysics`, `ClearSkidStateAndSound`, `ProcessFootstepAnimation`, and `ProcessSkidDeceleration` against the original player-control block.
- Fixed two skid-cancel edge cases in `HandlePlayerJoyRight_PlatformOrAir` and `HandlePlayerJoyLeft_PlatformOrAir`:
  - When reversing direction at skid-start speed and `GameObjectSkidDirection` is already nonzero, the original returns immediately.
  - The previous C path could fall through into the later skid-cancel branch and clear a skid if the skid direction and X velocity had become opposed by collision/state side effects.
  - The C now performs the explicit `BNE RTS` equivalent before reaching the normal moving/skidding branch.
- Reconfirmed that airborne steering only accelerates horizontally when `Temp5E` indicates a fire/flap edge this frame. Joystick-only airborne input changes facing direction but does not modify X velocity.
- Reconfirmed that platform acceleration is still gated by `P0JoyDelay/P1JoyDelay`, while airborne steering is not delayed.
- Reconfirmed that `ApplyFlapPhysics` uses the original 16-bit `SEC/SBC` lift chain and clears `GameObjectPlatformSkipState` when the flap starts.
- Reconfirmed that airborne X-velocity clamping still runs through the shared `UpdateAirborneXPositionAndVelocity` path using `BirdPhysicsIndexMinByType/BirdPhysicsIndexMaxByType`.

Build verification:

```sh
make clean && make
./joust7800_port
```

Current smoke-test output:

```text
P0 state=04 x=46 y=A0 score=000000 lives=04
```

Still incomplete / future work:

- A dedicated gameplay-state test harness would help catch these edge cases automatically.
- The SFX bytecode interpreter remains representative rather than exact.
- Real MARIA output is still stubbed.
