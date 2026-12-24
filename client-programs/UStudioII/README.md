# UStudioII — RCA Studio II (1977) Emulator for Uzebox + UzeNet Coprocessor

Zero Studio-II-specific coprocessor firmware changes! The complete **RCA COSMAC CDP1802** microprocessor (all 256 opcodes, 16×16-bit registers, `D`/`DF`/`P`/`X`/`T`/`Q`/`IE`, `EF1`–`EF4`), **CDP1861 Pixie** `64×32` 1bpp video (`$0900–$09FF` stretched exact `2.5×` horizontally and `6×` vertically to `160×192` with 4 switchable CRT phosphor themes), **OUT 2** dual 10-key Studio II keypad scanner (`EF3`/`EF4`), and **`Q`-pin 600 Hz piezo buzzer** run inside the generic `vmcc` RISC VM (`COPROC_CMD_VM_STEP`).

## Bundled `.ST2` Cartridges (100% Native COSMAC 1802 Code, `"RCA2"` `.ST2` Format)
- `ST2FREEW.ST2` — **Freeway 1977**: Multi-lane highway traffic dodger (`4`/`6` steer, `2`/`8` speed, live score, `Q`-pin audio).
- `ST2SPACE.ST2` — **Space War 77**: Starship laser defender vs swooping alien wave (`4`/`6` move, `A`/`B` fire).
- `ST2TENNS.ST2` — **Tennis 2P**: 2-Player simultaneous Studio II tennis (`2`/`8` paddles, Solo AI fallback, 2P UzeNet lockstep netplay).

## Controls (Uzebox SNES Pad → Studio II 10-Key Keypad)
- **D-Pad**: `Up=2`, `Left=4`, `Right=6`, `Down=8`
- **A**: Key `0` (Fire / Action) | **B**: Key `5` (Alt Action)
- **Y / L / R / Start**: Keys `1` / `3` / `7` / `9`
- **Select**: Cycle CRT Phosphor Theme (1977 B&W TV / P31 Green / Amber / Cobalt Gold)
- **X**: Open 3-Tab `[SD]` / `[PUBLIC]` / `[NET2P]` Browser (`uzenet-emunet` `"studio2"`)
