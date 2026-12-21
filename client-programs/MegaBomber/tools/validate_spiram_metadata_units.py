#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
assert 'spiram=2' in (R/'gameinfo.properties').read_text()
assert 'spiram=2' in (R/'gameinfo_midi.properties').read_text()
assert 'spiram=64' in (R/'gameinfo_adpcm4.properties').read_text()
b=(R/'bootfs.c').read_text()
assert 'spi_banks<MB_ADPCM4_SPI_REQUIRED_BANKS' in b
print('PASS: packrom/runtime use 64KiB bank units: MIDI=2 banks/128KiB, ADPCM4=64 banks/4MiB')
