# Spy vs Spy project constraints

- Active target: the user-supplied `resources/Spy vs Spy (USA).gbc`, with
  `/home/datastream/dev/uzebox-master/demos/M14Test` as the rendering-engine
  reference. The user explicitly replaced the NES port objective. Retain NES
  material as historical work; do not continue optimizing it as the main port.
- Base new game logic on the original GBC source routines and verify state at
  gameplay-frame boundaries. Translate the required orchestration to AVR
  assembly; the reference engine's C game code is not a final-runtime exception.
- Use the native unscaled 160x144 GBC image for source comparisons. The older
  224x196 crop permission below applies only to the archived NES experiment.

- Correctness is measured by game state at gameplay-frame boundaries against
  original-ROM/TAS results. Source instruction, bus and interrupt-phase cycle
  matching is not required. Native scheduling and data movement may differ for
  performance; the physical Uzebox raster still needs exact hardware timing.
- The current user-approved scheduling target is 60 Hz game logic with
  consistent 30 fps rendering. Decimate presentation, not simulation, input
  sampling or original frame/NMI services. Qualify the two rates separately.

- Target a faithful native AVR assembly port. Keep source bank/address
  references with translated routines and verify semantics against the GBC ROM.
- Implement the final runtime in AVR assembly, including game logic and custom
  or modified video code as needed. Host asset extraction and verification tools
  may use other languages. The default runtime and raster are AVR assembly.
- Extract every game asset from the original ROM during the Makefile build.
  Keep source offsets and conversion metadata; do not substitute redrawn art.
- Generate data and analysis products under `data/`; keep the normal Uzebox
  Makefile under `default/`. Never modify the supplied source ROM.
- Distribute one padded `.uze` with its concatenated data payload attached by
  packrom's `dependency=` support. Deployment requires only that `.uze`.
- The final game has local play and optional Uzenet with rollback networking.
  Do not describe diagnostic or placeholder implementations as completed gameplay.
- The user permits requiring external SPI RAM for the finished port. Use it for
  assets, world state and rollback history as needed; determine minimum capacity
  from measured allocations. Keep deployment to the single padded `.uze`.
- SD access is permitted. Read or stream assets from the appended payload in
  that `.uze`; do not require separate runtime data files. Keep AVR executable
  code resident after launch: no Bootlib flash loading, executable overlays,
  chainloaded game parts, or runtime program-flash rewrites.
- Do not accept cropping/scaling, palette reductions or RAM tile limits as final
  fidelity compromises without the user's agreement.
- The user permits 240x196 or 224x196 for the Mode 13 variant. Keep artwork
  at 1:1 proportions and both room/HUD bands visible; crop the sides, do not scale.
- Read README.md and PORTING.md for current status and open implementation work.
