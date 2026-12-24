# UCHIP8 — CHIP-8 / Super-CHIP 1.1 Emulator for Uzebox + UzeNet Coprocessor

Zero CHIP-8-specific coprocessor firmware changes! The complete **CHIP-8 + Super-CHIP 1.1** virtual machine (`4 KiB` RAM, built-in `4×5` & `8×10` fonts, 60 Hz `DT`/`ST` timers, deterministic `CXNN` PRNG, `64×32` lo-res & `128×64` hi-res SCHIP modes, scroll opcodes, 8 RPL user flags, and 440 Hz `ST` square-wave audio) runs natively inside `COPROC_CMD_VM_STEP` (`14.1 KiB` total arena).

## Bundled `.CH8` Games (100% Authentic CHIP-8 Bytecode)
- `C8BRIX.CH8` — **Brix 8**: 3-row brick breaker (`4`/`6` paddle, BCD score, `ST` audio).
- `C8INVAD.CH8` — **Invaders 8**: Space Invaders vs marching alien squad (`4`/`6` move, `A`/`B` fire).
- `C8PONG2P.CH8` — **CHIP-8 Pong 2P**: Iconic 2-Player Pong (P1 `2`/`8`, P2 `C`/`D` with Solo AI fallback & 2P UzeNet lockstep netplay).

## Controls (Uzebox SNES Pad → 16-Key CHIP-8 Hex Keypad)
- **P1**: `Up=2`, `Left=4`, `Right=6`, `Down=8`, `A=5`, `B=0`, `Y=1`, `L=7`, `R=9`, `Start=A`
- **P2 (Local Pad 2 or Netplay Seat 2)**: `Up=C`, `Down=D`, `Left=3`, `Right=E`, `A=F`, `B=B`
- **Select**: Cycle CRT Theme (COSMAC Amber / Classic B&W / P31 Green / Octo Cyan)
- **X**: Open 3-Tab `[SD]` / `[PUBLIC]` / `[NET2P]` Browser (`uzenet-emunet` `"chip8"`)
