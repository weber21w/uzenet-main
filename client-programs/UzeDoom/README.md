# UzeDoom (256-Color ESP8266 Coprocessor Portal 3D)

`UzeDoom` is the coprocessor-first successor to MegaDoom (`client-programs/DoomNew/`).
MegaDoom preserves the pure ATmega644 software BSP + Mode 23 renderer; **UzeDoom strips all ATmega644 3D software rendering** and leans heavily on the UzeNet ESP8266 coprocessor (`COPROC_CMD_PORTAL_RENDER = 0x10` + `COPROC_FB_PACK_CCC`) paired with a 192×144 256-color RGB332 4×4 CCC SPI-RAM display (`video_ccc.S`).

## Architecture Split

- **ATmega644 (28.64 MHz):**
  - Cycle-exact 192×144 256-color RGB332 4×4 CCC NTSC video kernel (`src/video_ccc.S`) with zero-tear double buffering in 128 KiB SPI RAM (`0x00000` / `0x02000`)
  - 15,734 Hz 8-bit PWM procedural Doom SFX synth (`src/doom_audio.c`)
  - Dual-port SNES Joypad + SNES Mouse + Uzebus PS/2 Keyboard (`src/snes_pad.c`)
  - Lightweight Doom gameplay: BSP sector heights, wall-slide collision, live moving doors & lifts (patching 4-byte sector heights on the ESP8266), 32 pickups, 5 weapons, 3 roaming Doom Marine bots, projectiles, and classic Doom steel HUD with reactive Doomguy portrait (`src/doom_game.c`, `src/doom_hud.c`)

- **ESP8266 Coprocessor (`AT+COPROC=1`, 3.58 Mbaud turbo / 1.79 Mbaud fallback, <= 16 KiB arena):**
  - Full 2.5D BSP traversal, frustum clipping, perspective projection, and portal-aperture HLR (`COPROC_CMD_PORTAL_RENDER`)
  - 16×16 4-bpp column-major Doom wall textures (16), 16×16 4-bpp floor/ceiling flats (12), 64×32 cylindrical Phobos parallax skybox, and 8-band distance-fog RGB332 palette LUT
  - Depth-clipped 3D billboard sprites (Doom Marines, pickups, fireballs) + 256-color first-person weapon sprite, muzzle flash, crosshair, and alpha-blended red pain / golden pickup screen tint (`COPROC_CMD_FB_DRAW`)
  - Hardware-matched 4×4 CCC row encoding (`COPROC_FB_PACK_CCC`) streamed straight into SPI RAM back buffer (`4,032 B` per 192×84 3D frame)

## Controls

- **Move:** D-Pad Up/Down or `W` / `S`
- **Turn:** D-Pad Left/Right, Arrow Left/Right, or **SNES Mouse**
- **Strafe:** `L` / `R` shoulder buttons or `A` / `D`
- **Fire:** `B`, `Space`, or **Left Mouse**
- **Use (Doors / Lifts):** `A`, `E`, or **Right Mouse**
- **Switch Weapon:** `Y` / `X`, `Q`, or `1`–`5`
- **Render Mode (Textured / Cel-Outlined / Solid):** `SELECT` or `M`

## Building

```bash
PATH=/home/datastream/toolchains/avr-gcc-7.3/bin:$PATH make
```
