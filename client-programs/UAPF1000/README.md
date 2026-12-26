# UAPF1000 — 1978 APF-MP1000 / Imagination Machine Emulator

- **CPU**: Real Motorola 6800 8-bit CPU in UzeNet Coprocessor VM (`apf1000_vm.c`)
- **Video**: Motorola MC6847 VDG (32×16 Semigraphics-4 8-color + Alphanumeric, 128×192 in 1978 woodgrain bezel)
- **Audio**: 6821 PIA buzzer -> 15.7 kHz ADPCM4 APU
- **Bundled 6800 ROMs**: `ROCKETP.BIN`, `APFBRICK.BIN`, `APFDUEL.BIN` (`[NET2P]`)
- **EmuNet Hub**: `apf1000` (supports `.BIN`/`.ROM` up to 8 KiB + optional `APFBIOS.ROM`)
