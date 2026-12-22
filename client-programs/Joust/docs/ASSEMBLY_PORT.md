# Native assembly conversion

The target is an assembly game/client; leave the kernel unchanged. Convert coherent routines while
retaining portable C as a test oracle until each replacement is verified.
The reference C does not need to ship in the AVR program. Generated graphics
and constant tables are data, rather than remaining C gameplay to translate.

## Completed native sections

- Video scanout and sprite-blending inner loops.
- Coverage, tile shifting and occupied-cell marking.
- Prepartitioned two-axis coverage admission (iteration 166).
- Two-voice ADPCM hsync mixer and resident loader wrappers/root lookup.
- Flap impulse, target selection, selected arithmetic and sprite descriptors.
- Grounded egg processing and hunter creation (iteration 138).
- Egg dispatch, falling physics and bounce/settle response (iteration 139).
- Shared platform/lava collision core (iteration 139).
- Platform edges, slipping and shallow-bridge adapters (iteration 140).
- Airborne bird/pterry movement, wrapping and troll/removal paths (iteration 141).
- Skid cleanup/deceleration and footstep animation (iteration 142).
- Player input, fire debounce and ground/air steering (iteration 143).
- Bird landing, platform bounce and support response (iteration 144).
- Shared object detection, bird collision dispatch and vertical bounce (iteration 145).
- Horizontal bounce, joust outcomes and bird-to-egg conversion (iteration 146).
- Player scoring, bonus lives, life checks and death processing (iteration 147).
- Egg pickup and player/pterry collision handling (iteration 148).
- ROM RNG, difficulty timer and pterry respawn timer (iteration 149).
- Enemy turn timers, altitude selection and proximity classification (iteration 150).
- Enemy action timer lookup, action selection and retargeting (iteration 151).
- Hunter rider-seeking, slide preparation/approach and pickup (iteration 152).
- Autopilot dispatch, flap wrapper and level AI setup (iteration 153).
- Pterry targeting, velocity setters, altitude reuse and animation (iteration 154).
- Pterry position selection, countdown, spawn dispatch and initialization (iteration 155).
- Pterry platform response, defeated animation and top-level processing (iteration 156).
- Troll target search, jump, grab/pull, holding and retreat (iteration 157).
- Wave bonus/level transition, start sequence and bird initialization (iteration 158).
- Wave classification, packed enemy decoding and platform restoration/dissolve (iteration 159).
- Egg-wave candidate validation and complete twelve-egg placement (iteration 160).
- Event scheduler, delay encodings and cancellation/retry adapters (iteration 161).
- Active event dispatch, lava sparkles/rises, flames, bridge burning, death-state
  aliases and all three platform shake/dissolve sequences (iteration 165).

- Spawn-platform selection, wrapped proximity checks and full safety search (iteration 167).

- Bird birth animation, invulnerability exit, finalization and spawn setup (iteration 168).

- Two-channel tone/noise fallback in the fixed-cycle audio mixer (iteration 169).

- Complete bird initialization and spawn AI/timer helpers (iteration 171).

## Next sections

1. Spawn graphics/palettes, remaining game control and public arithmetic/gameplay helpers.
2. Sprite preparation, HUD and frontend.
3. Networking glue and foreground audio loading/playback control.

Kernel conversion is outside the requested scope; retain its existing C.

Each pass must fit flash, preserve RAM tiles and stack reserve, and compare
RAM writes, sound calls and boundary behavior against the retained reference.
Assembly does not automatically reduce SRAM; tile gains require actual data
or stack savings. Keep the single-file UZE audio dependency in every build.
