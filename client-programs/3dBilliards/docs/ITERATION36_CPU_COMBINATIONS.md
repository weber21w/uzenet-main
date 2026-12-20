# Iteration 36: optional CPU combination shots

The optional CPU opponent can now plan conservative two-object-ball
combinations.

## Planner

For every legal second ball and pocket, the CPU computes the first ball's exact
contact position behind that second ball. It then computes the cue-ball ghost
position required to send the first ball to that contact position.

A candidate is accepted only when all three sampled lanes are clear:

1. cue ball to the first-ball ghost point;
2. first object ball to the combination contact point;
3. second object ball to the selected pocket.

Both object balls must be legal balls for the CPU's current group. This avoids
using an opponent ball or the 8-ball as the first contact. When the CPU is on
the 8-ball, no two-ball combination is considered because there is only one
legal object ball.

Direct pots remain preferred. With all optional planners enabled the order is:

```text
direct pot -> combination -> one-cushion bank -> legal safety
```

During the thinking delay, `CPU COMBO SHOT` is displayed and the table shows
the first-ball route, the combination contact position, and the second-ball
route to the pocket.

## Build profiles

The established bank-shot profile remains the default CPU build:

```sh
make cpu-safe
make cpu
```

Combination profile without banks:

```sh
make cpu-combo-safe
make cpu-combo
```

Smallest CPU profile, with neither banks nor combinations:

```sh
make cpu-basic-safe
make cpu-basic
```

Diagnostic full planner:

```sh
make cpu-full-safe
```

The full bank-plus-combination profile may exceed the ATmega644 flash limit.
The official AVR-GCC `avr-size` result is authoritative.

A directional Clang-AVR object audit of `billiards_game.c` measured:

```text
basic CPU:             19,843 flash-like bytes
bank CPU:              23,351 flash-like bytes
combination CPU:       24,024 flash-like bytes
bank + combination:    26,378 flash-like bytes
```

These are not final linked game sizes. Combination support adds one persistent
byte for the second object-ball index; standard two-player builds allocate none
of the CPU state.

## Deliberate limits

The CPU does not yet search three-ball combinations, caroms, kiss shots,
cue-ball kicks, spin-assisted position play, jump shots, or masse shots.
