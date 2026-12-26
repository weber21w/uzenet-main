# UTI-86 — Multi-Model TI Z80 Graphing Calculator Emulator

Runs all **8 classic Z80 TI graphing calculators** at full **6.0 MHz / 60 FPS** on Uzebox + UzeNet Coprocessor (strict 30 KiB ESP8266 arena compatible: 28,452 B used):

| Model | LCD | Formats | Optional Real System ROM |
|---|---|---|---|
| **TI-86** | 128×64 memory-mapped (`$FC00–$FFFF`) | `.86P` (`$D748`) | `TI86.ROM` |
| **TI-85** | 128×64 memory-mapped (`$FC00–$FFFF`) | `.85S` / `.85P` | `TI85.ROM` |
| **TI-83 Plus** | 96×64 Toshiba T6A04 (`$10/$11`) | `.8XP` (Ion / MirageOS @ `$9D95`) | `TI83PLUS.ROM` |
| **TI-84 Plus** | 96×64 Toshiba T6A04 + Port `$20` | `.8XP` (`$9D95`) | `TI84PLUS.ROM` |
| **TI-83** | 96×64 Toshiba T6A04 | `.83P` (`$9327`) | `TI83.ROM` |
| **TI-82** | 96×64 Toshiba T6A04 | `.82P` | `TI82.ROM` |
| **TI-73** | 96×64 Toshiba T6A04 | `.73P` (`$9D95`) | `TI73.ROM` |
| **TI-81** | 96×64 Toshiba T6A04 | Open OS / 32K ROM | `TI81.ROM` |

## Built-In Clean-Room Open TI OS & 4 Bundled Games
- **Open Multi-TI OS**: Interactive scientific calculator (`+`, `-`, `*`, `/`, `x²`, `ANS`) + 4-curve function grapher (`Y1..Y4` with trace crosshair), adapting automatically between 128×64 (TI-86/85) and 96×64 (TI-83+/84+/83/82).
- **`SNAKE86.86P`**: TI-86 wide-screen 128×64 Snake & 2P `[NET2P]` Tron Duel.
- **`BLOCKDUD.8XP`**: TI-83+ Block Dude 3-level puzzle platformer.
- **`PHOENIX8.8XP`**: TI-83+ 60 FPS Phoenix vertical space shooter.
- **`FALLDOWN.8XP`**: TI-83+ 1P & 2P `[NET2P]` Falldown.

## Controls
- **`START`** or **`Tab`/`F12`**: Open 3-tab Browser (`[SD]`, `[PUBLIC]`, `[NET2P]` Party Lobby) & press **`X`** to switch calculator models.
- **`SELECT`**: Toggle **`[KEYP]`** (5×6 interactive on-screen TI keypad) ↔ **`[GAME]`** (D-Pad arrows, `A`/`B`=`2ND`, `Y`=`ALPHA`, `X`=`ENTER`, `L`=`CLEAR`, `R`=`MODE`).
- **PS/2 Keyboard**: Direct digits (`0–9`), operators (`+`, `-`, `*`, `/`, `.`), `Enter`, `Esc` (`CLEAR`), `Backspace` (`DEL`), `G` (`GRAPH`), `Y` (`Y=`), `Z`/`Space` (`2ND`), `X` (`ALPHA`), `S` (`X²`), `Arrows`/`WASD`.
