# Pass 5 implementation notes

## Added

- 16-WAD circular player collision.
- Two-iteration tangent wall sliding.
- Two-player canonical simulation state.
- Tiny monochrome remote-player outline rendered in BSP subsector order.
- Remote-player center LOS guard; portal aperture remains the partial clipper.
- SSG 9-pellet hitscan with short-lived wall impact puffs.
- Non-instant rocket and plasma projectile pool.
- Rocket wall explosion/splash and direct hits.
- Player health, respawn and frag accounting.
- Monochrome first-person SSG / rocket / plasma artwork with cheap animation.
- Catacombs-derived direct UzeLink transport, input-delay rings and handshake.
- 60 Hz simulation/link servicing independent of the default 30 Hz presentation.

## Host checks

Strict `-Wall -Wextra -Werror` host compilation passes for:

- `DoomWireframe.c`
- `SerialLink.c`
- `NetworkWorkspace.c`

Deterministic gameplay harness results:

- centered SSG test: 4/9 pellets hit, target 100 -> 52 HP, 5 wall puffs
- rocket test: projectile spawns and kills centered target
- plasma test: projectile hits centered target for 20 damage
- legal spawn circle is not reported blocked

Remote-player wall-occlusion sweep:

- 329 legal opposite-side views generated from static collision edges
- pre-LOS implementation showed same-leaf leaks
- current implementation: 0/329 emitted remote-player fragments through the
  tested solid wall

## Hardware validation still needed

No AVR toolchain is installed in the development container, so real flash/SRAM
size and direct two-console link behavior must be checked with the user's build.
