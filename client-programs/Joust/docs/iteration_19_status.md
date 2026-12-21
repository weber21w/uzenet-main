# Iteration 19 status

Focus: per-frame gameplay ordering audit around player/bird/pterry processing.

Added / changed:

- Kept `UpdateAllGameObjects()` in the original object order:
  - pterry countdown
  - eggs `$18 -> $0D`
  - pterrys `$0C -> $0A`
  - birds `$09 -> $00`
  - troll
- Audited `RunAllBirdsProcessing()` against the original branch layout:
  - born1 delay
  - invincible spawn animation
  - born2 spawn-platform safety
  - enemy autopilot before common collision/physics
  - player egg/input/demo-autopilot before pterry collision
  - bird-to-bird collision only while alive
  - platform interaction before airborne physics
  - on-platform skid/footstep logic last
- Fixed pterry platform collision bit decoding. The previous C translation shifted before testing, so it tested collision bits one position too high. The pterry path now matches the original LSR/carry order:
  - bit 0: right-side hit -> face left and reverse X
  - bit 1 or bit 2: shallow/top hit -> adjust Y by -2
  - bit 3: left-side hit -> face right and reverse X
  - negative collision byte: bottom hit -> adjust Y by +2
- Refactored player joystick handling into normalized right/left helpers matching the original two-ASL flow. This removes dead/unreachable C from the old implementation and makes it explicit that only right/left are consumed by the gameplay movement branch.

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

- More exact player-control branch details can still be audited against the assembly, especially skid cancel edge cases.
- The SFX bytecode interpreter remains representative rather than exact.
- A dedicated gameplay-state test harness would be useful before Uzebox targeting.
