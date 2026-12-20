# Iteration 35 — CPU bank shots and legal safeties

## One-cushion bank planning

The optional CPU opponent now searches one-cushion object-ball banks when no
clear direct pot exists. For each legal ball and pocket it:

1. reflects the pocket through each of the four cushion lines;
2. intersects the object-to-reflected-pocket line with the cushion;
3. rejects contact points inside corner or side-pocket openings;
4. computes the ghost cue-ball centre for the object-to-cushion path;
5. checks the cue, inbound object, and outbound object lanes;
6. scores cut severity and total travel with a bank-shot penalty so direct pots
   remain preferred.

The CPU think screen labels these attempts `CPU BANK SHOT`. The selected object
path, cushion contact, and outbound pocket path are drawn while the CPU pauses
before shooting. The existing cue-placement coordinates are reused to retain
the cushion point, so the visible guide requires no path buffer.

## Legal safety fallback

The old fallback used angle zero when no usable pot was found. That could miss
all legal balls and produce an avoidable foul.

The replacement searches legal first contacts that drive the object ball to a
safe section of a cushion. It validates both the cue-to-ghost and
object-to-cushion lanes. If the table is completely snookered, it aims at the
least-obstructed legal ball rather than firing in an arbitrary direction.

This is still a compact tactical fallback, not a multi-turn position-play
search.

## Build profiles

Banks are enabled in the normal CPU profiles:

```sh
make cpu-safe
make cpu
```

If the linked program exceeds the ATmega644 flash budget, retain the corrected
safety planner while omitting bank-search code:

```sh
make cpu-basic-safe
make cpu-basic
```

The normal two-player builds remain unchanged.

## Memory and validation

The persistent CPU state grows by one byte for the selected target-ball index.
The bank contact point reuses `gPlaceX/gPlaceY`, and the chosen pocket reuses
`gM.called_pocket`; no trajectory array or copied physics state is allocated.

Host object measurements are directional only: enabling bank search adds about
1 KiB of x86 text over the corrected CPU-basic planner. The official linked
AVR-GCC `avr-size` result is authoritative.

`tools/test_iter35_cpu.c` verifies:

- legal target filtering and direct-pot planning;
- reflected one-cushion contact geometry;
- one-cushion candidate discovery;
- legal cushion safety planning;
- called-pocket selection on the 8-ball;
- CPU ball-in-hand placement;
- both bank-enabled and bank-disabled CPU configurations.
