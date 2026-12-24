# UZX81 — Sinclair ZX81 (1981) Emulator for Uzebox + UzeNet Coprocessor

A full-speed **Sinclair ZX81 / Timex Sinclair 1000 (16K RAM Pack)** emulator running 100% on generic UzeNet Coprocessor primitives (**zero ZX81 firmware hardcoding**):

- **Zilog Z80A @ 3.25 MHz** (`COPROC_CPU_Z80`, 65,000 T-states/frame @ 50 Hz PAL).
- **16 KiB Sinclair RAM Pack** (`$4000–$7FFF`, mirrored at `$8000–$FFFF`) + **8 KiB ROM** (`$0000–$1FFF`, mirrored at `$2000–$3FFF`).
- **Auto-detects optional `ZX81.ROM` (8 KiB)** on SD, or boots the bundled **Clean-Room Open ZX81 ROM** with interactive Sinclair BASIC (`[K]` cursor) and direct `.P` machine-code execution.
- **Pixel-Exact `32×24` ULA Display (`5×8` glyphs = `160×192` 1:1!)**:
  - Parses both collapsed variable-length and expanded `24×33` `D_FILE` layouts via `$400C/$400D`.
  - Authentic 64-character Sinclair ZX81 font + inverse video + all 16 2×2 semi-graphics blocks + dithered grey stipple (`0x08..0x0A`, `0x88..0x8A`).
  - Press **`SELECT`** anytime in-game to cycle 4 authentic CRT tints (**Paper White**, **Inverted Dark**, **P31 Green Phosphor**, **P3 Amber CRT**).
- **Zon X-81 AY-3-8910 PSG + ULA Beeper** routed through 4 generic APU voices (15,734 Hz FAST16 ADPCM4).
- **3-Tab Sinclair Membrane Browser (`[SD]` / `[PUBLIC]` / `[NET2P]`)** with strict `.P` / `.P81` / `.81` validation, Host→Client `.P` transfer, and 2P lockstep netplay over `uzenet-emunet` (`"zx81"`).

## Bundled `.P` Software
- `ZXBASIC.P` — Sinclair ZX81 16K Interactive BASIC (`[K]` cursor + `A`/`START` 3D grey-stipple wave demo).
- `MAZOGS81.P` — First-Person 3D Monster Maze with shaded corridor perspective, live 9×9 automap, Rex stalker AI, and Zon X-81 heartbeat audio.
- `DUEL81.P` — ZX81 Star Duel (2P UzeNet Lockstep & Solo AI).

## Building
```bash
python3 tools/gen_uzx81_assets.py
make -C default clean all
```
