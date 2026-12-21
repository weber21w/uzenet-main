# Iteration 08 Status

Focus: spawn/rebirth exactness.

Implemented:

- Exact `State_Born1` delay transition to `State_Born2` remains active.
- Added translated `BirdBorn2Processing` path:
	- Player life gate before spawning.
	- Enemy `EnemyIsSpawning` gate.
	- Pterry-present delay before enemy spawn.
	- Spawn point safety check using candidate platform order.
	- Spawn platform, X/Y, invincible state, zeroed velocity/in-air/hunter setup.
	- Birth SFX selection by object index.
- Added translated `BirdBorn1Processing` / invulnerability animation path:
	- `BirdInvulnerable` countdown.
	- Type A / Type B animation-state sequence tables.
	- Enemy release of `EnemyIsSpawning` at state 1.
	- Player invulnerability SFX state.
	- Player early-exit from spawn animation on fire or joystick input.
	- Final state-normal transition and fire debounce setup.
- Added exact spawn safety behavior:
	- Players scan spawn platforms 0 -> 3.
	- Enemies scan spawn platforms 3 -> 0.
	- Reject dissolved platforms.
	- Reject active objects within Y < $1E and X < $28 of spawn point.
	- Reject another invincible object on the same spawn platform.
	- Return `$FF` in `Temp60` when no safe point exists.
- Added spawn palette/display-list side effects:
	- `SetPlayerPaletteInRam` player/enemy cases.
	- `SetPlayerSpawnInvulnerablePalette`.
	- `SetPlayersSpawnPalette` spawn palette cases.
	- `UpdatePlatformDLWithSpawnedBirdGfx` writes the spawn platform object bytes and rider/bird palette-width bytes into RAM.
- Added missing tables:
	- `BirdSpawnInvulnAnimStateSequence_TypeA`
	- `BirdSpawnInvulnAnimStateSequence_TypeB`
	- `BirdPaletteAndWidthLUT`
	- `RiderPaletteAndWidthLUT`
- New-game/cold-init now initializes all four spawn-platform availability flags to `$01`.

Build check:

```sh
make clean && make
./joust7800_port
```

Remaining gameplay-critical areas:

- Player death/explosion/rebirth visual sequence is still simplified.
- Display-list rendering is still a RAM-side shim, not real MARIA output.
- Attract/menu/game-start flow remains skeletal.
- Demo mode/autopilot player handling is not fully exact.
