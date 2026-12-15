# Recovery pass 05 - four-rabbit link renderer correction

Pass 05 corrects an invalid optimization in pass 04. `RAM_TILES_COUNT` in Uzebox
Mode 3 is compositor working storage; it cannot be reduced just by counting the
number of logical player objects. Jump'n Bump also has four rabbits in link play.

## Renderer/video correction

- `MAX_PLAYERS` is 4 in every build.
- `RAM_TILES_COUNT` is restored to 39 in every build.
- `MAX_SPRITES` is restored to 23 in every build.
- All four rabbits are rendered in link mode, consuming descriptors 0..15.
- The pass-04 24-RAM-tile / 16-sprite link profile is removed completely.

The compact 192-tile background bank is unchanged. This correction concerns the
Mode-3 RAM-tile compositor pool, not the flash background tile bank.

## Four-rabbit link simulation

The one-byte direct-link protocol remains unchanged and still transmits only the
three gameplay buttons for the two human players:

- P0: linked human
- P1: linked human
- P2: deterministic bot
- P3: deterministic bot

P2/P3 bot AI executes locally on both consoles from the same deterministic world
state, so the extra rabbits require no additional UART bandwidth. The common RNG
seed, canonical P0/P1 inputs, bot update order, collision order, and simulation
frame counter remain part of the identical lockstep simulation. Camera position
remains local-only visual state.

## Logic correction found during audit

Pass 04 accidentally applied rightward run acceleration twice while leftward
acceleration was applied once. Pass 05 restores one acceleration step in each
direction and adds a host regression for left/right symmetry.

## What remains from pass 04

The valid pass-04 optimizations remain:

- signed 16-bit Q10.6 player physics instead of 32-bit 16.16;
- collision-derived grounded/ice state;
- u8 pad/state/frame fields;
- u8 link simulation/capture counters;
- one-byte adaptive link protocol and duplicate-as-repair behavior;
- target-leading, stomp-evasion, ledge-aware, deterministic bot AI;
- linker `--relax`.

With four player records restored, the Q10.6 player-state saving is approximately
40 bytes versus pass 03 (about 68 bytes versus about 108 bytes for four player
records), rather than the erroneous pass-04 claim based on only two players.

## Validation

`make host-test` now covers:

- normal four-rabbit gameplay;
- tiny adaptive link protocol, both roles;
- four-rabbit link gameplay, both roles;
- all 16 rabbit sprite descriptors active in a common viewport;
- deterministic P2/P3 bot input in link mode;
- adaptive lag growth/recovery and repair;
- u8 frame wrap;
- stable grounded state;
- left/right acceleration symmetry;
- background/sprite asset bounds;
- fixed 39 RAM tiles / 23 sprite build configuration.

Final AVR Program/Data figures and physical two-console rendering still require
the user's normal Uzebox toolchain/hardware test.
