# UADVVIS — 1982 Entex Adventure Vision Emulator

- **CPU**: Real Intel 8048 (MCS-48) 8-bit MCU in UzeNet Coprocessor VM (`advvis_vm.c`)
- **Display**: 150×40 spinning-mirror crimson LED array scaled 1×2 (150×80) inside a tabletop arcade bezel
- **Audio**: COP411L sound synthesizer mapped to 15.7 kHz ADPCM4 APU
- **Bundled 8048 ROMs**: `ADVDEFND.BIN` (Red Horizon Defender), `ADVCOBRA.BIN` (Crimson Cobra), `ADVDUEL.BIN` (1P/2P `[NET2P]` Mirror Duel)
- **EmuNet Hub**: `advvis` (supports `.BIN`/`.ADV` carts + optional `ADVBIOS.ROM` system ROM)
