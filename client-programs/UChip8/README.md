# UChip8 — CHIP-8 / Super-CHIP 1.1 / XO-CHIP (1977–2014) Emulator for Uzebox

**CHIP-8, Super-CHIP 1.1, and 4-Color XO-CHIP** interpreter for Uzebox + UzeNet Coprocessor, built on generic coprocessor primitives (no firmware or WASM changes, no flash wear, ~29.3 KiB Arena — fits the 30 KiB ESP8266, ESP32-C3, and Web arena).

## Standards Supported
- **Classic CHIP-8 (1977, COSMAC VIP):** Full opcode set, 64×32 display, 4×5 built-in hex font (`$0000-$004F`), 60 Hz delay & sound timers, hardware XOR collision flag (`VF`), and 440 Hz buzzer.
- **Super-CHIP 1.1 (1991, HP-48):** `00FF`/`00FE` 128×64 hires display, `00CN` scroll down, `00FB`/`00FC` scroll right/left, `DXY0` 16×16 hires sprites, `FX30` 8×10 large hex font (`$0050-$00EF`), and `FX75`/`FX85` RPL flags.
- **XO-CHIP (2014, Octo):** 16 KiB RAM (`$0000-$3FFF`), `FN01` dual-bitplane **4-color** graphics, `00DN` scroll up, `5XY2`/`5XY3` register ranges, `F000 NNNN` 16-bit addressing, and `F002`/`FX3A` 128-bit pattern pitch audio (PULSE + LFSR @ 15,734 Hz ADPCM4).
- **Quirks:** one quirk set per mode, picked from the extension (`.CH8`/`.C8` = CHIP-8, `.SC8` = SCHIP, `.XO8` = XO-CHIP). A CHIP-8 ROM that runs a SCHIP or XO-CHIP opcode switches to that mode, and a SCHIP ROM that runs an XO-CHIP opcode switches to XO-CHIP. In netplay both machines use P1's mode.
  - CHIP-8 (COSMAC VIP): `8XY1/2/3` reset `VF`, `8XY6/8XYE` shift `VY`, `FX55/FX65` advance `I`, `BNNN` jumps to `NNN+V0`, sprites clip at the edges.
  - SCHIP 1.1: no `VF` reset, `8XY6/8XYE` shift `VX`, `FX55/FX65` leave `I`, `BXNN` jumps to `XNN+VX`, sprites clip, hires `DXYN` sets `VF` to the number of rows that collided or were clipped, `FX75/FX85` take `X` up to 7.
  - XO-CHIP (Octo): no `VF` reset, `8XY6/8XYE` shift `VY`, `FX55/FX65` advance `I`, `BNNN` uses `V0`, sprites wrap, `FX75/FX85` take `X` up to 15.
  - Not emulated: the VIP "display wait" (one sprite per frame), SCHIP 1.1's half-pixel lowres scrolls and 8×16 lowres `DXY0`.
- **Speed:** 14 / 24 / 36 / 52 CHIP-8 ops per 60 Hz frame (built-ins pick theirs; SD and downloaded ROMs use 24). That is VIP-like for CHIP-8, but far below Octo's default for XO-CHIP, so XO-CHIP ROMs written for Octo speeds run slow. Each frame is one coprocessor VM step (65,535 VM steps max): the built-ins use about 4.7K (CHIP-8) to 12K (DUNGEON) on average and 20K at most; a frame of only scrolls, clears or 16×16 two-plane sprites stays under 61K because the op loop stops early once its estimated cost is spent, and a frame that still ran out of fuel would be continued on the next VM step, not restarted.
- **4 Live-Switchable 4-Color Palettes (`L`/`R` in-game):** Octo Vivid 4-Color, Classic Green CRT, Amber Phosphor, and Ice Neon Arcade.

## Built-In Software (Zero SD Card Required!)
1. **`*CHIP-8 INVADERS`** (`INVADERS.CH8`) — Classic 64×32 CHIP-8 alien formation shooter with XOR hit detection, BCD score, and buzzer SFX.
2. **`*BRIX BREAKOUT`** (`BRIX.CH8`) — Classic 64×32 CHIP-8 brick-smashing paddle game with live score & deflection physics.
3. **`*SCHIP RACER`** (`RACER.SC8`) — Super-CHIP 1.1 128×64 hires highway racer with `00CN` hardware scroll, `DXY0` 16×16 cars, and `FX30` large font.
4. **`*XO-CHIP DUNGEON`** (`DUNGEON.XO8`) — Full 4-color XO-CHIP 128×64 dungeon adventure with dual-plane 16×16 Knight, Slimes, Treasure Gem, and live `F002`/`FX3A` pattern music!

## Controls
- **D-Pad / Arrows:** Hex Keys `2` (Up), `8` (Down), `4` (Left), `6` (Right)
- **A (`S` key):** Hex Key `5` (Fire / Primary Action)
- **B (`A` key):** Hex Key `7` (Secondary Action)
- **X / Y / Start:** Hex Keys `9` / `1` / `0`
- **L / R (`Q`/`W`):** Cycle 4-color CRT/Octo palette live in-game!
- **Select (`Tab`):** Open UChip8 Game Browser (`[GAMES]` / `[PUBLIC]` / `[NET2P]`)
- **SD Card:** Place `.CH8`, `.SC8`, `.XO8`, or `.C8` ROMs in the SD root directory (up to 15.5 KiB).
