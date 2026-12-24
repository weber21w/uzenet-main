# USG1000 — Sega SG-1000 / SC-3000 (1983) Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Sega SG-1000 / SC-3000** emulator running on an ATmega644 Uzebox paired with the UzeNet Coprocessor — with **zero firmware or WASM changes**.

## Architecture
- **CPU**: Generic `COPROC_CPU_Z80` @ 3.579545 MHz NTSC (`59,659` T-states/frame @ 60 Hz) with native Z80 I/O port hooks (`COPROC_IO_HOOK_FLAG_Z80_IO`) and level-sensitive TMS9918A VBlank `/INT` (`IM1 $0038`) plus SG-1000 II PAUSE `/NMI` (`$0066`).
- **Video**: Native coprocessor GPU TMS9918A renderer (`COPROC_FB_OP_TMS9918`) outputting into a `160×192` 16-color packed 4bpp framebuffer (`COPROC_FB_FLAG_PACKED_4BPP`) with all 4 TMS9918A modes (Graphics I, Graphics II, Multicolor, Text) + 32 hardware sprites (8×8, 16×16, 2× magnification, early clock, 4/line, collision & 5th-sprite flags), streamed via `DIRTY_RLE`.
- **Audio**: Texas Instruments **SN76489AN** 4-channel PSG (3× square-wave tones + 1× 16-bit white/periodic LFSR noise) on 4 generic APU voices → 15,734 Hz `FAST16` ADPCM4.
- **Memory & Cartridges**:
  - Up to **48 KiB** Sega SG-1000 / SC-3000 cartridges (`.SG`, `.SC`, `.SF7`, `.ROM`).
  - Cartridges `<= 16 KiB` load directly into arena `SLOT_ROM` (zero flash writes); cartridges `24 KiB–48 KiB` use firmware-managed `COPROC_CMD_FLASH_SLOT` cache with automatic 8 KiB `$8000–$9FFF` cart-RAM support (e.g. *The Castle*) and 8 KiB `$C000–$DFFF` system RAM.
- **Bundled `.SG` Games**:
  - `SGFLICK.SG` — **SG-1000 Flick-Dash**: Multi-tier Graphics II arcade action with 16×16 hero bird, following chicks, patrolling alley cats, bonus bells, and 3-ch SN76489 chiptune.
  - `SGJACK.SG` — **Star Jacker SG**: Vertical arcade shooter with scrolling starfield, 16×16 Sega starfighter + twin wingmen, enemy saucer waves, lasers, and explosions.
  - `SGDUEL.SG` — **Sega Duel 2P**: 2-Player UzeNet Lockstep Star Arena (also playable solo vs AI) with destructible shields, glowing stars, and 16×16 starfighters.
- **Networking**: 3-tab `[SD]` / `[PUBLIC]` / `[NET2P]` Sega SG-1000 browser on `uzenet-emunet` platform `"sg1000"` with Host→Client ROM transfer and 2P lockstep netplay.

## Controls
| Action | SNES Gamepad |
|---|---|
| D-Pad | Move |
| `A` / `Y` | SG-1000 Button 1 (Fire A) |
| `B` | SG-1000 Button 2 (Fire B) |
| `START` | SG-1000 II Pause (NMI) |
| `X` | Return to Browser Menu |
| `L` / `R` (Menu) | Switch `[SD]` / `[PUBLIC]` / `[NET2P]` Tabs |
