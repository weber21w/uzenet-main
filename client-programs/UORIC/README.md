# UORIC — 1983 Oric-1 / Oric Atmos Emulator

- **CPU**: Native MOS 6502A @ 1.0 MHz (`COPROC_CPU_6502`)
- **Video**: Oric ULA — 240×200 Hi-Res (`$A000–$BF3F`) & 40×28 Text (`$BB80–$BFDF`) with authentic Oric Serial Attributes in 8 RGB colors
- **Audio**: 6522 VIA (`$0300–$030F`) + General Instrument AY-3-8912 3-ch + noise PSG -> 15.7 kHz ADPCM4 APU
- **Bundled `.TAP` Cassette Games**: `XENON1.TAP`, `DEFENCE.TAP`, `ORICDUEL.TAP` (`[NET2P]`)
- **EmuNet Hub**: `oric` (supports `.TAP`/`.BIN`/`.ROM` + optional `BASIC10.ROM`/`BASIC11B.ROM`)
