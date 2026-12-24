# UC16 — Commodore 16 / Plus/4 (1984) Emulator for Uzebox + UzeNet Coprocessor

A full-speed **Commodore 16 (MOS 7501 + TED 7360)** emulator running 100% on generic UzeNet Coprocessor primitives (**zero C16 firmware hardcoding**):

- **MOS 7501 / 6502 @ 1.76 MHz PAL** (`COPROC_CPU_6502`, 35,200 cycles/frame @ 50 Hz PAL).
- **24 KiB Contiguous RAM** (`$0000–$5FFF`, `$6000–$7FFF` mirror) + **Clean-Room Open C16 KERNAL + BASIC 3.5 ROM** (auto-loads optional SD `C16KERN.ROM` 16 KiB).
- **TED 7360 Multi-Mode Video (`160×192` 16-Hue Palette)**:
  - **40×24 Color Text** (`4×8` PETSCII = `160×192` exact, zero clipping, blinking hardware cursor `$FF0C/$FF0D`).
  - **160×192 Multicolor Bitmap (1:1 Native!)** — 4 TED hues per 4×8 cell (`$2000` bitmap + `$0C00` chroma + `$FF15/$FF16`).
  - **320×192 Hi-Res Bitmap** (2:1 downsample).
- **TED 2-Channel Square + White Noise Audio** (`$FF0E–$FF12`) routed to 3 generic APU voices (15,734 Hz FAST16 ADPCM4).
- **3-Tab Commodore 16 Charcoal/Silver/Rainbow Browser (`[SD]` / `[PUBLIC]` / `[NET2P]`)** with strict `.PRG`/`.C16`/`.P00` validation, Host→Client `.PRG` transfer, and 2P lockstep netplay over `uzenet-emunet` (`"c16"`).

## Bundled `.PRG` Software
- `C16BASIC.PRG` — Iconic `COMMODORE BASIC V3.5 / 12277 BYTES FREE` prompt with PS/2 typing + `A`/`START` 16-hue TED Multicolor Wave & 2-Voice Synth Demo.
- `JACKATTK.PRG` — Vibrant 160×192 16-hue TED Multicolor Bitmap action-puzzle with gems, boulders, patrolling TED-bots, exit portal, and TED chiptune.
- `TEDDUEL.PRG` — 160×192 16-hue TED Multicolor 2P UzeNet Star Duel & Solo AI.
