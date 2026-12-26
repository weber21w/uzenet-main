# UzePrion (3D Zarch / Virus on ESP8266 Coprocessor VM + UzeNet 2P)

`UzePrion` adapts [`tpnk-dev/prion-pico8`](https://github.com/tpnk-dev/prion-pico8) (a PICO-8 *Zarch*/*Virus* demake built on the Zarchy 3D engine) to the **Uzebox + UzeNet ESP8266 Coprocessor** with **crisp 16-color per-pixel 4bpp 3D graphics** (`160×160` total / `160×128` undistorted 4:3 viewport) and **2-Player UzeNet Co-op & Dogfight** multiplayer.

## Architecture Split

- **ESP8266 Coprocessor (`AT+COPROC=1,0,19712`, 3.58 / 1.79 / 895K / 447K baud, `vmcc` Bytecode VM):**
  - `vm/prion_vm.c` compiles with `custom-firmware/tools/vmcc/vmcc.py` into a compact `19,688 B` (`15,628 B` code + `4,060 B` data, `--stack 512`) `VM_CODE` + `VM_DATA` image loaded into the coprocessor `19.25 KiB` arena — fitting comfortably inside a physical ESP8266's `29,696 B` DRAM heap alongside the framebuffer and RLE scratch buffer.
  - Runs the complete deterministic fixed-point 3D simulation pipelined during active NTSC video: wrapping 32×32 heightmap terrain, launchpad refueling base, viral land infection, hovercraft flight physics, all 22 PRION 3D polygon models (`tools/gen_prion_models.py` with authentic 16-color PICO-8 PRION shading), ground shadows, homing missiles, particles, tractor beams, and 10 attack waves (Seeders, Drones, Mutants, Bombers, Fighters, Pests, Attractors, Mystery Craft).
  - Invokes `__fb_draw()` (`COPROC_VM_SYS_FB_DRAW`) directly inside ESP8266 RAM to rasterize flat-shaded 3D triangles, crisp 3-tier sky bands, particles, and a single-op `COPROC_FB_OP_SPRITE` 16×16 radar minimap into a `COPROC_FMT_4BPP | COPROC_FB_FLAG_PACKED_4BPP` framebuffer (adaptive `160×128` 1-band on Web Emulator/ESP32, `160×44` 3-band `3.4 KiB` on physical ESP8266).
  - Streams lossless `COPROC_FB_PACK_RLE` scanlines (`0 B` `fb_prev`) into double-buffered Uzebox SPI RAM.

- **ATmega644 (28.64 MHz):**
  - Cycle-exact `160×160` 16-color per-pixel 4bpp SPI-RAM NTSC video kernel (`src/video_4bpp.S`, `9.000 clks/px`, dual 256 B palette LUTs, zero color bleed, zero horizontal jitter) double-buffered in 128 KiB SPI RAM.
  - 15,734 Hz 8-bit PWM 3-voice procedural SFX synth (`src/prion_audio.c`).
  - SNES Joypad + **SNES Mouse** (classic *Zarch* tilt flight!) + PS/2 Keyboard (`src/snes_pad.c`).
  - Crisp 40-column 4×8 instrument panel HUD (Score, Wave, Lives, Missiles, Fuel, Altitude, Virus %, FPS) (`src/prion_hud.c`).
  - Live 2-Player UzeNet Co-op & Dogfight matchmaking and deterministic lockstep input sync over `COPROC_CMD_UMX_IO` (`src/prion_net.c`, speaking the `uzenet-emunet` UMX1 protocol with platform `"prion"`).

## Controls

| Action | SNES Joypad | SNES Mouse | PS/2 Keyboard |
| :--- | :--- | :--- | :--- |
| Yaw / Pitch Tilt | D-Pad | Mouse X / Y | `WASD` / Arrows |
| Hover Thrust | `B` or `L` | Right Click | `Space` |
| Laser Cannon | `A` or `Y` | Left Click | `J` |
| Homing Missile | `X` or `R` | — | `K` or `M` |
| Menu / Restart | `START` | — | `Esc` / `Enter` |

## Building & Testing

```bash
PATH=/home/datastream/toolchains/avr-gcc-7.3/bin:$PATH make vm all

# Single-player headless CUzeBoxEX verification:
python3 tools/test_prion_headless.py

# Live 2-instance CUzeBoxEX UzeNet UMX1 Co-op matchmaking & lockstep test:
python3 tools/test_prion_netplay_2p.py
```

`"prion"` is registered in `uzenet-emunet/emunet_server.py` (`VALID_PLATFORMS`). When offline or no hub is reachable, 2P modes gracefully fall back to local launch.
