# UBBC — Acorn BBC Micro Model B Emulator for Uzebox + UzeNet Coprocessor

**UBBC** is a full Acorn BBC Microcomputer Model B (1981) emulator running on the Uzebox + UzeNet Coprocessor with **zero custom BBC firmware code** — built 100% on generic coprocessor primitives (`COPROC_CPU_6502`, `COPROC_IO_HOOK_VM`, `COPROC_FB_OP_SPRITE` + `COPROC_FB_PACK_DIRTY_RLE`, and 4 generic APU voices).

## Features
- **MOS 6502 @ 2.00 MHz** (`40,000` cycles/frame @ `50 Hz` PAL) with full 32 KiB Model B RAM (`$0000–$7FFF`).
- **Complete SHEILA (`$FE00–$FEFF`) Hardware VM (`bbc_io_vm.c`)**:
  - MC6845 CRTC (`$FE00–$FE01`) with hardware scrolling & cursor.
  - Video ULA (`$FE20–$FE21`) supporting **MODE 2** (160×192/256 8-color 1:1 native), **MODE 5** (160×256 4-color 1:1), **MODE 1/4/0**, and **MODE 7** (40×25 SAA5050 Teletext) + 16-entry color/flash LUT.
  - System VIA 6522 (`$FE40–$FE4F`) with 100 Hz Timer 1 IRQ, 50 Hz VSync CA1 IRQ, IC32 slow data bus, 8×10 BBC keyboard matrix, and SN76489 strobe.
  - User VIA 6522 (`$FE60–$FE6F`) & µPD7002 Analogue Joystick ADC (`$FEC0–$FEC3`).
- **SN76489 4-Channel PSG** (`4.00 MHz` -> 3 square tone channels + periodic/white LFSR noise).
- **Clean-Room Open BBC MOS 1.20 + Interactive BASIC ROM** (`bbc_os_rom.h`) with optional SD `OS12.ROM` / `BASIC2.ROM` auto-detection.
- **3-Tab Browser (`[SD]` / `[PUBLIC]` / `[NET2P]`)** with strict Acorn DFS `.SSD` / `.BBC` / `.ROM` validation, Host→Client `.SSD` transfer, and 2P lockstep netplay on `uzenet-emunet` (`bbc` platform).
- **Bundled Authentic DFS `.SSD` Discs**:
  - `REPTONB.SSD` (*Acorn Cavern* — MODE 2 8-color boulder/diamond action-puzzle + 4-ch SN76489 chiptune).
  - `STARBBC.SSD` (*BBC Starfighter* — MODE 2 8-color 2P UzeNet Duel & Solo AI arcade shooter).
  - `BBCBASIC.SSD` (*BBC Computer 32K* — Interactive MODE 7 Teletext & MODE 2 color demo).
