#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
mk=(ROOT/'default/Makefile').read_text()
defh=(ROOT/'videoModeRcProAm/videoMode.def.h').read_text()
vm=(ROOT/'videoModeRcProAm/videoMode.c').read_text()
checks={
    'default build selects stock-audio diagnostic': 'RCPROAM_ADPCM4 ?= 0' in mk,
    'default uses Uzebox VSYNC mixer': 'MIXER_TYPE_VSYNC' in mk,
    'stock Uzebox sound objects available': 'uzeboxSoundEngine.o uzeboxSoundEngineCore.o' in mk,
    'ADPCM4 remains selectable': 'RCPROAM_ADPCM4=1' in mk and 'adpcm4:' in mk,
    'ADPCM4 objects isolated to alternate branch': 'soundMixerSpiRamAdpcm4Stock.o soundMixerSpiRamAdpcm4Vram.o' in mk,
    'stock build keeps kernel audio timings': '#if RCPROAM_ADPCM4' in defh and '#define HSYNC_USABLE_CYCLES 230' in defh,
    'ADPCM4 build restores 224/62 contract': '#define AUDIO_OUT_HSYNC_CYCLES 224' in defh and '#define AUDIO_OUT_VSYNC_CYCLES 62' in defh,
    'GPIOR0 explicitly initialized': 'GPIOR0=0;' in vm,
    'GPIOR1 explicitly initialized': 'GPIOR1=0;' in vm,
    'GPIOR2 phase explicitly initialized': 'GPIOR2=0;' in vm,
    'split transaction state explicitly closed': 'spiram_adpcm_spi_transaction_open=0;' in vm,
    'staged fetch state explicitly cleared': 'spiram_adpcm_spi_fetch_valid=0;' in vm,
    'SPI RAM CS explicitly deselected': 'PORTA |= _BV(PA4);' in vm,
}
failed=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if failed: raise SystemExit(1)
print(f'PASS {len(checks)} pass134 audio-isolation checks')
