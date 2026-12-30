# UElectron — Acorn Electron (1983) Emulator for Uzebox + UzeNet Coprocessor

**Acorn Electron (1983)** emulator running on generic UzeNet Coprocessor primitives (`COPROC_CPU_6502`, `COPROC_IO_HOOK_VM`, `FB_OP_BITMAP_SCALE`, and 4-voice generic APU) with zero Electron firmware hardcoding and zero flash wear. Needs a coprocessor arena of at least 60 KiB (61 KiB for `ELKOS.ROM`, 77 KiB with `BASIC.ROM` too), so it does not run on an ESP8266.

## Hardware Emulated
- **CPU:** NMOS 6502 at **2.00 MHz** of guest time (33,333 cycles per 60 Hz Uzebox frame; the PAL frame is 40,000 cycles) with **32 KiB RAM** (`$0000–$7FFF`). RAM is not slowed in any mode (the real Electron runs RAM at 1 MHz, and halts the CPU in modes 0–3), so RAM-heavy code runs faster than on the real machine.
- **ULA (`$FE00–$FE0F`), checked against MAME's `electron_ula`:**
  - Interrupts (`$FE00` / `$FE05`): display end and RTC, each once per 50 Hz frame. No cassette (RxFull/TxEmpty/high tone) interrupts.
  - ROM select (`$FE05`): `$8000–$BFFF` shows the keyboard for ROM 8/9, `BASIC.ROM` (if on SD) for ROM 10/11, and `$FF` for the rest; with ROM 8–11 selected only 8–15 can be selected, as on the ULA.
  - Screen start address (`$FE02–$FE03`) with the ULA's wrap at `$8000`.
  - Video modes 0–6 on a 160×192 framebuffer: modes 2 and 5 are 1:1 horizontally, modes 1/4/6 are halved and mode 0/3 quartered. With the clean-room MOS the top 192 lines are shown 1:1 (the built-ins use 24 character rows); with a real MOS the whole 256-line screen is squeezed into 192 lines (6 of every 8 lines of each character row are kept).
  - Palette (`$FE08–$FE0F`) with the ULA's bit layout. The ULA has no hardware flash; the MOS flashes colours by rewriting the palette.
  - Sound (`$FE06` divider, `31,250/(N+1)` Hz, + `$FE07` gate), plus a non-Electron 3-voice expansion at `$FE10–$FE15` used by the built-ins, streamed at 15,734 Hz `FAST16` ADPCM4.
  - Not emulated: ULA register mirrors in `$FE10–$FEFF` (that space holds the expansion, the keyboard/pad ports and the ASCII queue used by the clean-room MOS and built-ins), cassette, and the 2 blank lines per row in modes 3/6 show palette colour 0 instead of black.
- **MOS ROM:** Loads a real 16 KiB `ELKOS.ROM` / `OS100.ROM` from SD if present (and `BASIC.ROM` / `BASIC2.ROM` for ROM 10/11), else boots the clean-room Open MOS with a canned BASIC-style banner (it has no BASIC interpreter). With a real MOS, an SD program is started after the MOS has booted, so its vectors and workspace are set up; the PS/2 keyboard is wired to the Electron key matrix (FUNC/CAPS = left Alt or Caps Lock, COPY = End).

## Built-In Games & Modes (Zero SD Card Required!)
- **`*CHUCKIE ELK`** — 1983 MODE 2 8-color girder/ladder/egg platformer with patrolling hens & grain piles
- **`*ELK HOPPER`** — 1983 Acornsoft-style MODE 2 Frogger with 4 traffic lanes, river logs & home bays
- **`*ZALAGA ELK`** — 1983 MODE 2 Galaga-style alien fleet shooter with 2P co-op & UzeNet Lockstep Netplay
- **`<ELECTRON BASIC>`** — boots the MOS: the clean-room Open MOS shows a banner, echoes PS/2 typing and plays ULA tones (no BASIC interpreter); a real `ELKOS.ROM` + `BASIC.ROM` boots into BASIC
- **SD / UzeNet:** Loads `.ELK` and `.BIN` programs from SD card, plus `[PUBLIC]` downloads and `[NET2P]` 2-player lockstep netplay on UzeNet platform `"electron"`

## Controls
- **D-Pad:** Move / Climb / Steer
- **A / B:** Jump / Fire / ULA Beep
- **PS/2 Keyboard:** Interactive Electron BASIC typing
- **SELECT:** Open / Return to UElectron Browser Menu
