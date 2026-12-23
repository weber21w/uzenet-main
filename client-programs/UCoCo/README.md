# UCoCo — TRS-80 Color Computer 1/2 Emulator for Uzebox + UzeNet Coprocessor

A full TRS-80 Color Computer 1/2 (CoCo) emulator running **100% on generic UzeNet Coprocessor primitives with zero CoCo-specific firmware hardcoding**:

- **CPU**: Motorola 6809E @ 0.895 MHz (`14,917` cycles/frame) via generic `COPROC_CPU_6809` + `COPROC_CMD_CPU_MEM_MAP` (16 KiB RAM + BASIC/EXTBAS + 4K/8K/16K Cartridges).
- **Peripherals (`coco_io_vm.c`, `vmcc` `IO_HOOK_VM` on `$FF00–$FFFF`)**:
  - **PIA0 (`$FF00–$FF03`)**: Full 7×8 CoCo keyboard matrix, analog joystick comparator (P1 Right & P2 Left X/Y + Fire buttons PA0/PA1), 60 Hz Field Sync IRQ, and generic idle-poll fast-forward.
  - **PIA1 (`$FF20–$FF23`)**: Cycle-accurate **6-bit Audio DAC** and **1-bit speaker** streamed via `COPROC_APU_W_PIN_EDGE` @ 894,886 Hz -> 15,734 Hz FAST16 ADPCM4 -> Uzebox HSync PCM mixer, plus MC6847 VDG mode bits.
  - **MC6883 SAM (`$FFC0–$FFDF`)**: Video mode `V0..V2`, display page address `F0..F6` (`F * 512`), and `$FFF0–$FFFF` vector redirection.
  - **MC6847 VDG**: 32×16 Alphanumeric + true 8-color Semigraphics 4 (`160×192` exact fit!), `CG1`, `PMODE 0/1/2/3`, and **PMODE 4 NTSC Artifact 4-Color** (`Black / Sky Blue / Orange / White`, toggleable via `L`/`R`) rendered via generic `COPROC_FB_OP_GLYPH_RUN` / `RECT` / `BLIT_COPY` into a 160×192 4bpp framebuffer.
- **ROMs & Bundled Clean-Room Software**:
  - Auto-detects real `BASIC.ROM` (8 KiB) and optional `EXTBAS.ROM` (8 KiB) on SD card if present.
  - Built-in **4 KiB Clean-Room Open CoCo Mini-BASIC** (`<COLOR BASIC>` entry in `[SD]` tab) with interactive green-screen `OK` prompt (`HELP`, `CLS`, `PRINT`, `SOUND`, `DEMO`).
  - `default/COCODASH.CCC` — 1P PMODE 4 NTSC Artifact 4-Color Space Shooter with 6-bit DAC SFX.
  - `default/COCOPONG.CCC` — 2P PMODE 3 4-Color Arena Pong / Netplay Duel (auto-AI until P2 moves or in 2P netplay) with 6-bit DAC SFX.
- **Networking (`[SD]` / `[PUBLIC]` / `[NET2P]`)**:
  - Connects to `uzenet-emunet` on platform `"coco"` for Public `.CCC` catalog downloads, 2P lockstep netplay, and automatic Host→Client CRC32-verified ROM transfer.

## Controls
- **SNES Joypad P1 / P2**: D-Pad = CoCo Right/Left Analog Joystick, `A`/`B`/`Y`/`START` = Fire Button, `L`/`R` = Cycle PMODE 4 NTSC Artifact phase (`B/O`, `O/B`, `Mono`), `SELECT` = Cart/BASIC/Net Browser.
- **PS/2 / Web Keyboard**: Full CoCo 7×8 keyboard matrix (`A-Z`, `0-9`, `Enter`, `Space`, `Backspace`, `Arrows`, `Shift`, `Esc=BREAK`, `Home/Del=CLEAR`), `F12`/`Tab` = Browser Menu.

## Build
```sh
make -C default
```
