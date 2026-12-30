# UzeDuke — 256-Color ESP8266 Coprocessor + 4-Player UzeNet v4 Edition

A coprocessor-first, 256-color RGB332 UzeDuke edition built by combining **UzeDoom**'s ESP8266 Portal-3D + 4×4 CCC SPI-RAM display pipeline with **MegaDoom** / **ArduGolf**'s 4-player UzeNet v4 lockstep and PA7 idle-boundary coprocessor muxing — while keeping all original Pass 53 wireframe UzeDuke files in the parent directory untouched.

## Architecture Split

- **ATmega644 (28.64 MHz):**
  - Cycle-exact **192×112 256-color RGB332 4×4 CCC** NTSC video kernel (`video_ccc.S`) scanning out of 128 KiB SPI RAM (`FB0=0x00000`, `FB1=0x02000`), with 64-byte blank-line UART RX catch ring
  - 15,734 Hz 2-voice 4-bit IMA ADPCM SFX mixer + looping 5,245 Hz SPI-RAM ADPCM soundtrack (`duke_audio.c`)
  - Dual-port SNES Joypad + SNES Mouse + Uzebus PS/2 Keyboard (`snes_pad.c`)
  - Deterministic 30 Hz 4-player gameplay (`duke_game.c`) with O(log N) X-sorted SPI-RAM collision (`gen_uzeduke_pack.py`), live doors & elevators patching ESP8266 sector heights, Build SE7 roof-shaft transporter, E1L1 mirrors, 7 security cameras / 5 viewscreen terminals, Jetpack, Portable Medipack, 5 weapons, and 3 AI bots
  - **4-Player UzeNet v4 Lockstep** (`../network/DukeNet.c`): `DUKE4NET` game ID, pure-binary PA7 entry, live `UN_SET_BAUD` to **894,886 bps** (149,148 / 115,200 fallbacks), drop-in late-join host snapshots (`UM_JOIN`), 4-seat `UM_DISPLAY_NAME` roster, `UM_STATUS_TEXT` v2 diagnostics, warm `UM_CANCEL` session reuse, and `UZROMID1` marker `UZEDUKE1`

- **ESP8266 Coprocessor:**
  - **Standalone mode** (`AT+COPROC=1,0` @ **3.58 Mbaud** turbo / 1.79 Mbaud / 895k fallback, with Hayes `+++` escape for saved-translink modules)
  - **Online PA7 mux mode** (`0x7E`/`0xA5` idle-boundary framing @ **894,886 bps** during live 4P UzeNet v4 matches)
  - Full 2.5D BSP + frustum + portal-aperture HLR, 16×16 4bpp Duke urban textures, 8×8 flats, 32×32 L.A. Night City parallax skybox, 8-band distance fog, depth-clipped & mirror-reflected billboards (`COPROC_CMD_PORTAL_RENDER`)
  - 256-color first-person Duke weapons, muzzle flash, rail/shrinker beam, security-camera night-vision tint, pain/pickup alpha tints (`COPROC_CMD_FB_DRAW`)
  - Hardware-matched 4×4 CCC block & delta streaming (`COPROC_FB_PACK_CCC | COPROC_FB_READ_DELTA`) + hardware TRNG (`COPROC_CMD_STATE_HASH`)

## Bundled Maps & Music (`UZEDUKE.DAT` / `UZFILES1`)

`UZEDUKE.uze` bundles `UZEDUKE.DAT` directly via a `UZFILES1` trailer (also readable standalone from SD):
- **E1L1 — HOLLYWOOD** (Hollywood Holocaust: 821 verts, 42 BSP nodes, 1,264 segs, 138 sectors, 9 doors, 2 lifts, 2 mirrors, 7 security cameras, 5 viewscreens, 2 SE7 roof-shaft transports, 11 DM starts — 11,886 B geometry arena; full 256-color textures fit 16 KiB arena, with automatic solid-shaded + cel-outline fallback on 12 KiB online arenas)
- **E1M1 — HANGAR**, **MAP01 — ENTRYWAY**, **MAP07 — DEAD SIMPLE**, **MAP32 — GROSSE** (bonus deathmatch arenas, all textured even in 12 KiB online arenas)
- **5 looping 4-bit IMA ADPCM music tracks** (`track_00_title` .. `track_04_rooftop`)

## Controls

- **Move:** D-Pad Up/Down or `W` / `S`
- **Turn:** D-Pad Left/Right, Arrow Left/Right, or **SNES Mouse**
- **Strafe:** `L` / `R` or `A` / `D`
- **Fire:** `B`, `Space`, or **Left Mouse**
- **Use (Doors / Elevators / Security Cameras):** `A`, `E`, or **Right Mouse**
- **Jump:** `X`
- **Switch Weapon (Pistol / Shotgun / Ripper / RPG / Shrinker):** `Y`, `Q`, or `1`–`5`
- **Jetpack Toggle:** `L + X` or `F`
- **Portable Medipack:** `R + Y` or `H`
- **Render Mode (Textured / Textured+Outline / Solid):** `SELECT` or `M`
- **Music Toggle:** `N`
- **Scoreboard / Pause:** `START` or `ESC`

## Building

```bash
PATH=/home/datastream/toolchains/avr-gcc-7.3/bin:$PATH make -C coproc clean all
```
