# UChannelF — Fairchild Channel F (1976) Emulator for Uzebox + UzeNet Coprocessor

Full **Fairchild Channel F** (1976) emulator running the **entire Fairchild F8 (`3850` + `3851`) CPU**, `128×64` 8-color row-palette VRAM, 3-tone audio (`1000 / 500 / 120 Hz`), and 2-Player 8-way JetStik controllers **100% inside the generic `vmcc` coprocessor RISC VM (`COPROC_CMD_VM_STEP`)** — **zero coprocessor firmware or WASM changes**!

- **CPU**: Complete 256-opcode Fairchild F8 (`3850`) CPU (64-byte scratchpad, ISAR octal indirect addressing, `PC0`/`PC1`/`DC0`/`DC1`, inverted Sign flag `W`, BCD arithmetic) + clean-room 2 KiB native F8 BIOS (`cf_bios_gen.h`, optional real `CHANNELF.ROM` override on SD)
- **Video**: `128×64` 2bpp VRAM with authentic per-row columns `125` & `126` 8-color palette switching (`Black`, `White`, `Red`, `Blue`, `Green`, `Light Green`, `Light Blue`, `Light Gray`), scaled cleanly `120→160` × `64×3=192`
- **Audio**: Exact 3-tone Port 5 generator (`1000 Hz`, `500 Hz`, `120 Hz`) via 15,734 Hz FAST16 4-bit ADPCM
- **Cartridges**: Up to 8 KiB `.CHF` (and validated `0x55`-magic `.BIN`) ROMs + 2 KiB Cart Static RAM (`$2800–$2FFF`) in `~29 KiB` total arena (zero flash writes)
- **Multiplayer & Browser**: 3-tab `[SD]` / `[PUBLIC]` / `[NET2P]` browser on `uzenet-emunet` (`"channelf"` platform) with Host→Client `.CHF` transfer and 2-Player simultaneous JetStik (`Port 1` & `Port 4`) lockstep netplay

## Bundled Games (`default/`)
- `CFHOCKY.CHF` — *Channel F Hockey*: 1976 Light-Green ice rink with 2P/AI paddles, bouncing puck, and 3-tone beeps
- `CFDODGE.CHF` — *Dodge It CF*: Light-Blue 8-way JetStik arena with ricocheting dodgeballs and target gems
- `CFDUEL.CHF` — *Tank Duel 2P*: 2-Player simultaneous JetStik desert tank battle over UzeNet (with Solo AI fallback)

## Controls
- **D-Pad**: JetStik 8-way push/tilt (`Up` / `Down` / `Left` / `Right`)
- **A**: Push Down (Fire) | **B**: Pull Up | **L / R**: Twist CCW / CW
- **START / SELECT**: Console `START` / `MODE`
- **X**: Open 3-tab Browser / Host 2P Room
