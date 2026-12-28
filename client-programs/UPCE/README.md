# UPCE — NEC PC Engine / TurboGrafx-16 (1987) Emulator for Uzebox

Full-speed **NEC PC Engine / TurboGrafx-16 (1987)** emulator for Uzebox + UzeNet Coprocessor, built 100% on generic coprocessor primitives (zero firmware or WASM changes, zero flash wear for built-in & 8K/16K HuCards, ~36.0 KiB Arena).

## Hardware Emulated
- **CPU:** HuC6280-compatible 6502 core (`COPROC_CPU_6502`) with 8 KiB Work RAM (`$0000-$1FFF`), hardware I/O trap (`$2000-$3FFF`), and Arena RO / Flash RO HuCard ROM mapping (`$C000-$FFFF`).
- **Video (HuC6270 VDC + HuC6260 VCE):** Authentic 4-bitplane interleaved 8×8 BG tiles (`$1000-$13FF`), 4-bitplane 16×16 Hardware Sprites (`$2000-$24FF`), 32×32 scrollable Background Attribute Table (`$0000-$03FF`), 64-sprite SATB OAM (`$3E00-$3EFF` + `$13` DMA), smooth pixel `BXR`/`BYR` hardware scrolling, RCR split-screen HUD scrolling, and 9-bit GRB333 VCE palette mapped to a vivid 16-color TurboGrafx-16 master palette at 160×192.
- **Audio (HuC6280 PSG):** 6-channel 5-bit wavetable & noise PSG (`$2800-$2807`) driving 4 concurrent Generic APU voices (3 wavetable-duty PULSE + 1 LFSR percussion/SFX) @ 15,734 Hz ADPCM4.
- **Input:** Authentic 4-bit muxed `SEL`/`CLR` TurboPad port (`$3000`) + 2-player `[NET2P]` netplay and `[PUBLIC]` library on platform `pce`.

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
