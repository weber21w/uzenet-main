# UPCE — NEC PC Engine / TurboGrafx-16 (1987) Emulator for Uzebox

**Experimental.** A PC Engine-style subset for Uzebox + UzeNet Coprocessor, built on generic coprocessor primitives (no firmware or WASM changes, no flash wear for the built-ins and 8K/16K images, ~43 KiB Arena; the coprocessor must offer at least 48 KiB, so an ESP8266 is not enough).

It is **not a HuC6280 emulator and does not run real HuCards.** The CPU is the firmware's NMOS 6502 core at about 1.92 MHz (32,000 cycles per 60 Hz frame, against 7.16 MHz on hardware), with no MPR banking, no HuC6280/65C02 opcodes and the 6502 vector layout. It runs the built-in programs below, which were written for its fixed memory map, and other programs written the same way.

## What is emulated
- **CPU:** NMOS 6502 core (`COPROC_CPU_6502`) with 8 KiB Work RAM (`$0000-$1FFF`), the I/O trap (`$2000-$3FFF`) and a linear ROM map (`$C000-$FFFF`, or `$8000-$FFFF` for 32 KiB images; no banking).
- **Video (HuC6270 VDC + HuC6260 VCE subset):** 32×32 BAT (`$0000-$03FF`) with per-tile palettes, 64 8×8 BG tiles decoded from VRAM `$1000-$13FF`, 20 16×16 sprite patterns from `$2000-$24FF`, 64 SATB sprites (`$3E00-$3EFF`) with palette, H/V flip and CGX/CGY sizes, `BXR`/`BYR` scrolling, a static RCR split, VBlank IRQ1 and the SATB DMA status/IRQ. The 512-entry VCE palette is mapped to the nearest of 16 master colours at 160×192. Not emulated: sprite-behind-BG priority, RCR raster IRQs, VRAM-VRAM DMA, VRAM reads outside the BAT, VCE reads.
- **Audio (PSG subset):** 6 channels (`$2800-$2809`) on 4 generic APU voices (channels 3-5 share one) @ 15,734 Hz ADPCM4. Wavetables become a pulse duty; DDA mode is not emulated; balance is mixed to mono.
- **Timer:** `$2C00-$2C01`, one count per 275 core cycles (1024 HuC6280 cycles scaled to this core's clock), with the TIQ IRQ.
- **Input:** 4-bit muxed `SEL`/`CLR` pad port (`$3000`, pads 1-2 of a TurboTap) + 2-player `[NET2P]` netplay and `[PUBLIC]` library on platform `pce`.

## Built-In HuCard Software (Zero SD Card Required!)
1. **`*BONK'S ADVENTURE`** (`BONK.PCE`) — Smooth horizontal-scrolling prehistoric jungle (`BXR`), animated Bonk with headbutt spin-bonk, Green & Purple Dinos, Giant Meat, Smiley Flower, and cheerful tropical HuC6280 melody + drums.
2. **`*BLAZING LAZERS`** (`LAZERS.PCE`) — Smooth vertical-scrolling space fortress trench (`BYR`), Gunhed Starfighter, rapid Twin Ion Lasers, swooping Red Interceptors, Purple Cruiser Boss with explosions, and driving 16-bit synth arpeggio.
3. **`*BOMBERMAN '93`** (`BOMBER.PCE`) — Classic emerald grass & steel/brick arena, White Bomberman, ticking bombs & fiery blasts, Orange Ballom & Purple enemies, and upbeat HuC6280 chiptune music.
4. **`<TURBO SYSTEM>`** (`SYSTEM.PCE`) — Interactive 1987 PC Engine / TurboGrafx-16 16-color showcase, mascot gallery, and HuC6280 PSG test.

## Controls
- **D-Pad / Arrows:** TurboPad 8-way D-Pad
- **A (`S` key):** TurboPad Button I (Jump / Fire / Drop Bomb)
- **B (`A` key):** TurboPad Button II (Spin-Bonk / Secondary)
- **Start (`Enter`):** TurboPad RUN
- **Select (`Tab`):** Open UPCE Game Browser (`[GAMES]` / `[PUBLIC]` / `[NET2P]`)
- **SD Card:** Place `.PCE`, `.BIN`, or `.ROM` files in the SD root directory.
