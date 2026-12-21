# Local movement preview

The normal firmware now draws a predicted local hero while waiting for the
other console's input. Both consoles retain the same confirmed-input game
rules. There is no speculative combat, world simulation, state snapshot or
rollback. No world state is sent by this feature.

The live build still uses the UART cable transport. The opt-in `UZENET=1`
integration now exercises this preview through the v4 endpoint; see
[network/INTEGRATION.md](network/INTEGRATION.md) for tests and remaining flash
and firmware gates. It is not enabled in the normal package yet.

## Bounds and behavior

- `LOCAL_PREVIEW=1` by default in normal builds; `LOCAL_PREVIEW=0` disables it.
  Make tracks the setting. TAS defaults to zero and rejects enabling it.
- Draw into a temporary five-byte `{x,y,pose}`. Never write predicted coordinates
  into either player's gameplay context, actor records, or serialized state.
- At most two movement steps: one outstanding local input and the latest pad.
  The maximum displacement is eight pixels per axis for the fastest upgrade.
- Use each hero's speed and diagonal-speed tables. Probe the same static terrain
  footprint, with conservative axis sliding and normal horizontal wrapping.
  Actor-list collision is intentionally not predicted: the compositor borrows
  that cache, and enemies can change when the remote input arrives.
- Suppress preview during pause, death, attack/recovery, poison, exits, teleports,
  and transitions. Fire/potion inputs hold position. Start/Select suppress the
  whole preview, including its pending input.
- After eight video fields without confirmation (about 133 ms), return to the
  confirmed view. A persistent stall never walks the player through the level.
- The camera remains confirmed. Corrections are bounded but currently snap;
  this pass does not add interpolation or remote-player prediction. A crowded
  melee or tight corner can therefore show small visual corrections.
- While input is missing, the main loop restores/composes sprites and refreshes
  display state without running MonstersTick or GameAudioTick. Existing frame
  miss reporting and deadline-yield behavior remain enabled.

## Memory and implementation

`preview-motion.S` performs the bounded prediction. `preview.inc` retains the
C comparison implementation. `PreviewObstruction` enters the pure terrain
phase of the existing probe and skips its cached actor-list phase.

| Build | Flash | Static SRAM | Gross stack space |
| --- | ---: | ---: | ---: |
| Prior normal | 61,218 | 3,915 | 181 |
| Normal with preview | 61,432 | 3,919 | 177 |
| TAS, unchanged | 65,170 | 3,901 | 195 |

The normal BL5 application limit is 61,440 bytes: eight bytes remain. Persistent
preview state is only the live input and confirmation clock (four bytes).
The net firmware increase is 214 bytes after size recovery. Normal builds use
the kernel's existing NO_EEPROM_FORMAT option because the game has no EEPROM
reader or save writer; startup no longer formats unused EEPROM. This leaves
BL5 metadata and the reference initializer alone. Normal-only compiler options
also recover space without changing source-level gameplay rules. Experimental
Ricochet/effect conversions and whole-program relayouts were not adopted.

## Focused verification

- `python tools/check_preview.py`: 32,768 AVR assembly/C comparisons, including
  ordered terrain probes, all hero speeds, input combinations, walls, wrap,
  cancellation guards, and confirmation-clock wrapping.
- `python tools/check_preview_native.py`: 19 native cases using real SPI
  collision helpers; live SRAM outside the temporary view and all 128 KiB of
  SPI RAM remain unchanged. Sampled calls cost 1,291 cycles for a live cardinal
  step, 4,051 for two diagonal steps, and 6,963 for a blocked cardinal step.
  Minimum isolated-call stack guard: 130 bytes. This is not a complete-frame
  stack measurement.
- `python tools/check_preview_loop.py`: actual loaded game loop, both local
  player identities. Delayed remote input visibly offsets the hero while shared
  player/counter/camera fields and all SPI bytes stay unchanged. Expiration
  returns to confirmed position. A later valid input packet advances exactly
  one game update.
- Fixed-raster check: 16,184 surviving protected bytes match. Only the two
  unreachable, non-raster EEPROM helpers disappear from the old protected set.
- Isolated TAS rebuild: 65,170 bytes and exactly the previous UZE SHA-256:
  `d8c939423085f21f255163f35203e26600460f3940f5d8f126627ed3b506601a`.

Reports are under `build/local-preview/`. Loop tests inject delayed/confirmed
UART input in the emulator; no physical cable, Internet latency soak, or new
crowded two-player frame-budget benchmark was run. Use the same
`default/cuzebox.exe` for every fixture; no executable copies are created.
