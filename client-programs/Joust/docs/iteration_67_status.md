# Iteration 67 status

Focus: non-graphics cleanup and API readability.

Graphics work remains intentionally paused. This iteration follows the request to stop using redundant `Joust` prefixes on game-wide function and variable/type names where the code is already clearly part of the Joust port.

Implemented:

- Renamed core game entry points:
  - `JoustColdInit()` -> `ColdInit()`
  - `JoustFrame()` -> `Frame()`
  - `JoustNmiProcessNormalGame()` -> `NmiProcessNormalGame()`
- Renamed frontend helpers:
  - `JoustFrontendFrameGate()` -> `FrontendFrameGate()`
  - `JoustFrontendIsGameMode()` -> `FrontendIsGameMode()`
  - `JoustFrontendMode` -> `FrontendMode`
- Renamed CPU helper shims:
  - `JoustCpu_GetCarry()` -> `Cpu_GetCarry()`
  - `JoustCpu_SetCarry()` -> `Cpu_SetCarry()`
  - `JoustCpu_ADC()` -> `Cpu_ADC()`
  - `JoustCpu_SBC()` -> `Cpu_SBC()`
  - `JoustCpu_ROL()` -> `Cpu_ROL()`
- Renamed platform/input API types and functions:
  - `JoustInputState` -> `InputState`
  - `JoustPlatform_*()` -> `Platform_*()`
  - `JoustVideo_AddSpriteStub()` -> `Video_AddSpriteStub()`
  - `JoustUzeboxRawInput` -> `UzeboxRawInput`
  - `JoustUzeboxInput_*()` -> `UzeboxInput_*()`
  - `JoustUzeboxRuntime_*()` -> `UzeboxRuntime_*()`
  - `JoustUzeboxRuntimeVideoStats` -> `UzeboxRuntimeVideoStats`
- Renamed the non-graphics semantic helper functions added in recent passes:
  - bird-spawn helpers now use `GetBirdSpawn...()` names
  - AI/troll/physics helpers now use `GetAI...()`, `GetTroll...()`, and `GetBirdPhysics...()` names
  - wave helpers now use `DecodeEnemyWave...()`, `GetWave...()`, `GetEnemy...()`, and `BuildPlatformPresentBitmask()` names
  - egg-wave helpers now use `GetEggWave...()` names
  - spawn-platform helpers now use `GetSpawn...()`, `SpawnObjectStateIsIgnored()`, `IsSpawnPlatformAvailable()`, and `ObjectBlocksSpawnPlatform()` names
- Updated all call sites, public headers, tests, runtime glue, desktop tools, and docs touched by those names.

Intentionally left for later:

- Graphics/view/backend names such as `JoustView*`, `JoustVideoMode3Like*`, `JoustVideoMode24Rle*`, and `JoustUzebox*` asset/backend symbols remain prefixed for now because graphics work is paused and those namespaces still help separate renderer/view layers.
- `JOUST_*` compile-time macros and include guards remain prefixed to avoid preprocessor collisions.
- File names remain unchanged for now.

Validation:

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile check passed with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run passed with `make -n`.
