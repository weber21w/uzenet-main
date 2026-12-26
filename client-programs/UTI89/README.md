# UTI-89 — Motorola 68000 TI-89 / TI-89 Titanium / TI-92 Plus Emulator

Our first **Motorola 68000** (`COPROC_CPU_68000`) emulator for **Uzebox + UzeNet Coprocessor** — running 100% client-side on generic coprocessor primitives inside the strict 30 KiB ESP8266 arena (`27,286 / 30,720 B` used!).

## Highlights
- **Motorola 68000 @ 10.0 MHz** (`166,667` cycles/frame @ 60 Hz) running authentic big-endian 68K machine code.
- **1:1 Full-Width 160×100 4-Shade Grayscale LCD** directly memory-mapped at authentic TI-89 `$4C00` (Plane 0) and `$5400` (Plane 1) with 10-strip dirty-hash RLE streaming.
- **Built-In Clean-Room Open 68K TI-89 OS** (`ti89_os_gen.h`, 8 KiB):
  - **F1: HOME** — 32-bit signed integer calculator (`+`, `-`, `*`, `/`, `X^2`, `(-)`), history, and `ANS`.
  - **F2: 2D GRAPH** — 160×100 curve plotter (`sin(x)`, `x^2`, `cos(2x)`, `abs(x)`) with interactive trace cursor (`F5` cycles curves).
  - **F3: 3D PLOT** — Real-time rotatable **3D wireframe surface grapher** (`z = sin(r)/r`, `z = x*y`, saddle) with 4-shade depth shading (`F5` or Left/Right rotates angle!).
  - **F4: CAS FACTOR** — Symbolic integer prime factorization (defaults to `360 = 2*2*2*3*3*5`; compute any positive number in HOME then press `F4`!).
- **Bundled `.89Z` 68000 Games** (official `**TI89**` container format, `TRAP #0` graphics/input/audio API):
  - `PHNX89.89Z` — 160×100 4-shade *Phoenix 89* space shooter.
  - `MARIO89.89Z` — 160×100 4-shade *Mario 89* side-scrolling platformer.
  - `DUEL89.89Z` — 160×100 4-shade 1P/2P `[NET2P]` *Lightcycle 89* arena duel.
- **Interactive 6×4 Virtual TI-89 Keypad + Full PS/2 Keyboard + Game Pad Mode** (`SELECT` toggles `[KEYP]` ↔ `[GAME]`).
- **EmuNet Hub (`ti89`) + Party Lobby v2**: 3-tab `[SD]`, `[PUBLIC]`, and `[NET2P]` browser (`START` / `Tab`).

## Controls
- **START / Tab / F12**: Open 3-Tab Browser (`[SD]` / `[PUBLIC]` / `[NET2P]`) & Model Switcher (`X`: TI-89 / TI-89T / TI-92+).
- **SELECT**: Toggle `[KEYP]` (Virtual TI-89 Keypad) ↔ `[GAME]` (Direct Game Pad).
- **`[KEYP]` Mode**: D-Pad moves cursor, `A`/`B` presses key, `Y`=`ENT`, `X`=`F3:3D`, `L`=`F1:HOME`, `R`=`F4:CAS`.
- **`[GAME]` Mode**: D-Pad moves, `A`/`B` action/jump/fire, `L`=`CLR`.
- **PS/2 Keyboard**: `F1..F5`, `0..9`, `+ - * /`, `Enter`, `Esc` (`CLR`), `Backspace` (`DEL`), Arrows / `WASD`, `Space`/`Z` (`A`), `X` (`B`).

## Building
```bash
python3 tools/gen_ti89_assets.py
make -C default clean all
```
