# UATOM — Acorn Atom (1980) Emulator for Uzebox + UzeNet Coprocessor

**UATOM** emulates a 1.0 MHz MOS 6502 Acorn Atom on an Uzebox with SPI RAM and the UzeNet ESP8266/WebAssembly coprocessor, offloading the CPU, hardware I/O, MC6847 VDG graphics, and 1-bit speaker audio onto the coprocessor:

- **6502 CPU @ 1.0 MHz** (`COPROC_CMD_CPU_CONFIG`, `CPU_MEM_MAP`, `CPU_STEP`): 16 KiB Atom RAM (`$0000–$3FFF`, with automatic 12 KiB fallback on 56 KiB arenas), 6 KiB direct-mapped VRAM (`$8000–$97FF`), and 12 KiB ROM space (`$C000`, `$D000`, `$F000`).
- **Coprocessor `vmcc` I/O + MC6847 GPU Renderer (`atom_io_vm.c`)**:
  - Intel 8255 PPI (`$B000–$B3FF`): 10×6 keyboard matrix + `SHIFT`/`CTRL`/`REPT`, VDG mode/CSS control, MC6847 Field Sync (`FS` bit 7), and 1-bit speaker (Port C bit 2 & BSR mode).
  - MOS 6522 VIA (`$B800–$BFFF`): T1/T2 timers, IER/IFR, IRQ line.
  - All 9 MC6847 VDG modes rendered on the coprocessor GPU (`256×192` packed 2bpp framebuffer via `__fb_draw()` + `GLYPH_RUN`/`RECT`/`BLIT_COPY` + LUT expansion), streamed to Uzebox SPI RAM Bank 0 via dirty-band `COPROC_FB_PACK_DIRTY_RLE` at `1,789,772 bps`.
- **Coprocessor APU Pin-Stream Speaker**:
  - Cycle-accurate 1-bit speaker transitions stamped at 1.0 MHz via `__apu_write(COPROC_APU_W_PIN_EDGE)` → 15,734 Hz `FAST16` 4-bit ADPCM → UNOS double-buffered HSync PCM audio.
- **Uzebox Display & Controls**:
  - 288×216 2bpp 4+4 split-palette SPI RAM video: Bank 0 switches live to authentic MC6847 CSS 0/1 palettes while Bank 1 keeps an independent bottom HUD bar (`UATOM 1MHZ <MODE> CSS<0/1> ROM:<ATOM|UATOM> F12/SEL:SD`).
  - Full PS/2 Set-2 keyboard mapping + SNES gamepad (`SELECT` / `Tab` / `F12` opens SD `.ATM` Browser).
- **ROMs & `.ATM` Software**:
  - Auto-loads user-supplied `AKERNEL.ROM` + `ABASIC.ROM` (+ optional `AFLOAT.ROM`), or combined 12 KiB `ATOM.ROM`, from the SD card root.
  - When original Acorn ROMs are absent, boots a built-in clean-room 6502 Atom OS ROM (`DEMO`, `CLEAR 0..4`, `CLEAR 4A`, `CSS 0/1`, `BEEP`, `HELP`) with standard Atom MOS vectors (`$FFE0`/`$FFE3`/`$FFE7`/`$FFF4`).
  - Includes `default/BOUNCE.ATM` (standalone 6502 `CLEAR 4a` 4-color bouncing box + speaker SFX demo), also bundled via `UZFILES1` into `default/UATOM-web.uze`.

## Building

```bash
# Optional: regenerate VM bytecode header, clean-room ROM, font, and BOUNCE.ATM
python3 tools/gen_atom_assets.py

# Build ATmega644 ROM (UATOM.UZE)
make -C default all
```
