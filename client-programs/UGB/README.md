# UGB — Game Boy (DMG-01) Emulator for Uzebox + UzeNet Coprocessor

Full Nintendo Game Boy (DMG-01, 1989) emulator running **100% on generic UzeNet Coprocessor primitives** (zero Game Boy firmware hardcoding!):

- **CPU:** Sharp SM83 @ `4.194304 MHz` (`70,224` T-states/frame @ `59.73 Hz`) via `COPROC_CPU_Z80` + `COPROC_CPU_CFG_SM83`.
- **Video:** Pixel-exact **1:1 `160×144` LCD** centered inside an embossed DMG-01 bezel (with glowing Battery LED & Magenta/Navy stripes), accelerated via native `COPROC_CMD_FB_TILE_BLIT` (2bpp BG, Window, 40 OAM sprites, 8×8 & 8×16, X/Y flip, BG priority, mid-frame LYC STAT raster splits).
- **6 Live LCD Palettes** (`L`/`R` shoulder buttons in-game): `DMG` (Classic Olive), `PKT` (Pocket Silver), `SGB` (Warm Amber), `ICE` (Ocean Blue), `RED` (Virtual Crimson), `MNT` (Midnight Mint).
- **Audio:** 4-channel DMG APU (`NR10–NR52` Pulse 1+Sweep, Pulse 2, Wave/Triangle, 15/7-bit LFSR Noise) mapped to 4 generic coprocessor APU voices.
- **Cartridges:** Strict Nintendo-logo SD `.GB`/`.GBC` filter, 32 KiB–512 KiB ROMs streamed to coprocessor flash with hardware `COPROC_CMD_CPU_BANK_MAP` MBC1/MBC3/MBC5 banking.
- **2P Virtual Game Boy Link Cable (`[NET2P]`):** Real `$FF01` (`SB`) / `$FF02` (`SC`) + Serial IRQ (`$0058`) bridged frame-for-frame over `uzenet-emunet` (`"gb"` platform) with Host→Client ROM transfer.
- **Bundled Cartridges:**
  - `GBQUEST.GB` (32 KiB): 1P Dungeon Action-Adventure with OAM DMA sprites and 4-channel DMG chiptune.
  - `GBLINK.GB` (32 KiB): 2P Link Cable / Solo AI Starfighter Arena with LYC=16 raster-split scrolling starfield.

## Controls
- **D-Pad:** Game Boy D-Pad
- **A / Y:** Game Boy A · **B:** Game Boy B
- **START:** Game Boy Start · **SELECT:** Game Boy Select
- **L / R:** Cycle 6 authentic Game Boy LCD palettes live!
- **X** (or **F12 / Tab** on PS/2 keyboard): Return to `[SD]` / `[PUBLIC]` / `[NET2P]` Browser
