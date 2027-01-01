# Native CPU attack selector

`cpu_attack.c` ports MKDRONE's top-level `d_attack` control flow and its four
distance selectors. Input distance is the full native integer-root distance,
before the port halves coordinates. Source SCX thresholds are 55, 96 and 192.
All ten native difficulty columns remain available; mapping a port menu level
to one of them is a separate caller policy.

The selector preserves cornered-attack priority, airborne-counter queries,
Kano-charge counters, the clock-dependent drone-zone query, hard close/very-far
menus and their duplicated run entries. Each result names the source process
that must start. It does not manufacture controller input or collapse those
processes into an immediate ordinary attack.

The input booleans stand for native classifiers that still require integration.
`ZONE_RETREAT` names the start of `d_retreat_a11` within `nr_drone_zone`, before
that movement can consume additional random numbers or take an interruption.
This interface establishes selector control flow, not the complete drone task.

The independent host harness extracts and executes the original MKDRONE C
function bodies and menus. Leaf process entry transfers escape through a host
`setjmp` harness. Snapshot queries and the already-verified RNG API are adapters;
the source bodies determine branch ordering and random consumption. Tests cover
7,040 boundary/flag/seed combinations and a 4,096-step stateful sequence, comparing
both the selected process and every byte of RNG state. Undefined-behavior
checking is supported with `UMK3_CPU_RNG_SANITIZE=1`.

```sh
UMK3_CPU_RNG_SANITIZE=1 python3 -m unittest discover -s tools -p test_source_cpu_attack.py -v
python3 tools/check_cpu_attack_avr.py
```

The linked AVR check executes 3,520 native-distance/profile/snapshot cases,
reinitializes the linked SRAM tables, and checks results, RNG state, preserved
registers, stack restoration and the ABI zero register. Its initial GCC15.1.0
standalone build uses 1,046 flash bytes and 84 SRAM table bytes. These include
RNG code and arithmetic helpers and are not incremental game-ROM costs.

## Remaining integration

Leaf locomotion/attacks, animation, winner/facing/defensive interruptions,
classifiers, initial native seeds and game-wide RNG consumption remain separate
work. The production game continues using its adapted planner.

The C checkout also has a movement-return discrepancy to investigate:
`dist_retp` explicitly returns `SYSTEM_ZERO_SET`, making `d_walk_in_4_combos`
always exit after its stalk call. The supplied MK3 instructions now confirm both the constant return and the
caller branch; see `source_cpu_movement.verify`. UMK3 retail remains unverified.
Source selection is covered here; movement execution is a separate module.
