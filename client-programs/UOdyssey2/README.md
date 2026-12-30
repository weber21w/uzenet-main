# UOdyssey2 — Magnavox Odyssey² / Philips Videopac G7000 (1978) Emulator

**Magnavox Odyssey² / Philips Videopac G7000 (1978)** emulator for Uzebox + UzeNet Coprocessor built on generic primitives (no firmware or WASM changes, no flash wear; VM code + data + font need ~26 KiB of arena, 30 KiB is requested):

- **CPU:** **Intel 8048 (MCS-48)** interpreter (5,966 instruction cycles per 60 Hz frame as on NTSC hardware, 64 B internal RAM, 128 B external RAM, 1 KiB BIOS ROM, up to 8 KiB banked cartridge ROM, 8-level stack, VBlank interrupt, timer/counter with TF and the timer interrupt) running inside generic `COPROC_CMD_VM_STEP` (`o2_vm.c`).
  - **Speed:** games that wait for VBlank or the timer in a loop (all built-ins) run at 60 fps: the wait loop is detected and skipped. Code that keeps the CPU busy all frame runs at roughly 55-70 % of real speed, because one VM_STEP (65,535 steps of fuel) covers only part of a frame; the frame then continues in the next step. A busy frame costs about 10-19 VM steps per 8048 cycle.
  - Not emulated: the 8243 port expander, the T0 clock output, and pixel-exact collisions (bounding boxes are used).
- **Video & Sound:** **Intel 8244 VDC** (high-level, drawn once per frame):
  - 16-color Intel 8244 NTSC palette (8 hues × 2 luminance levels)
  - 9×8 Hardware Playfield Grid (`$C0–$E9`: horizontal/vertical bars, solid fill, dots)
  - 12 Single Characters (`$10–$3F`) + 4 Quad Characters (`$40–$7F`) via built-in 64-glyph 8244 Character ROM
  - 4 Custom 8×8 Hardware Sprites (`$00–$0F` + `$80–$9F`, normal & 2× double-size) + Hardware Collisions (`$A2`)
  - 24-Bit Shift-Register & Noise Audio (`$A7–$AA`) → `15,734 Hz` FAST16 ADPCM4 (`PULSE` + `LFSR`)

## Built-In Software (Zero SD Card Required!)
1. **`*K.C. MUNCHKIN!` (`KCMUNCH.BIN`)** — 1981 Odyssey² flagship maze chomper on the 9×8 cyan 8244 grid with animated K.C., patrolling Red & Magenta Munchers, and the bouncing Green Power Munchie.
2. **`*UFO!` (`UFO.BIN`)** — 1981 Odyssey² starfield space shooter with rapid laser, swooping Red & Green double-size alien saucers, hardware collisions, and 8244 noise explosions.
3. **`*PICK AXE PETE!` (`PICKAXE.BIN`)** — 1982 Odyssey² 3-tier mine-shaft platformer with ladders, jumping Pete, rolling Red & Magenta boulders, and the glowing Magic Pickaxe.
4. **`<SELECT GAME>` (Open Odyssey² BIOS)** — Iconic 1978 Magnavox Odyssey² rainbow `SELECT GAME` screen with 4 animated 8244 sprites and interactive shift-register sound chime.

## Controls
- **D-Pad / Arrow Keys:** Odyssey² 8-Way Joystick (`P1` / `P2`)
- **A / B (`S` / `A`):** Action / Fire / Jump / Chime
- **Start (`Enter`):** Membrane Key `1` (commercial carts that ask for a key; the built-in clean-room BIOS does not scan the keyboard and starts a cart by itself)
- **Select (`Tab`):** Open / Close UOdyssey2 Browser (`[GAMES]` / `[PUBLIC]` / `[NET2P]` on platform `odyssey2`)
