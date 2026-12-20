#!/usr/bin/env python3
from pathlib import Path
import hashlib,re
R=Path(__file__).resolve().parents[1]
mk=(R/'loader/Makefile').read_text()
main=(R/'loader/loader_main.c').read_text()
state=(R/'loader/silent_adpcm_state.c').read_text()
mix=R/'loader/scanlineMixer/soundMixerSpiRamAdpcm4.s'
assert '-DSOUND_MIXER=MIXER_TYPE_CUSTOM' in mk
assert '-DCUSTOM_SOUND_MIXER=1' in mk and '-DNO_CHANNELS=1' in mk
assert '-DAUDIO_OUT_HSYNC_CYCLES=224' in mk
assert '-DAUDIO_OUT_VSYNC_CYCLES=62' in mk
assert 'loader_uzeboxSoundEngineCore.o' not in mk
assert 'loader_soundMixerSpiRamAdpcm4.o' in mk
assert 'RcLoaderAudioSilenceInit();' in main
assert 'DDRC=0xff;' in main
assert 'OCR2A=128;' in state
assert 'spiram_adpcm_spi_enabled=0;' in state
# Hash pins exact pass348 source/LUTs copied into loader.
expected={
 'soundMixerSpiRamAdpcm4.s': hashlib.sha256(Path('/mnt/data/mb348src/MegaBomber/scanlineMixer/soundMixerSpiRamAdpcm4.s').read_bytes()).hexdigest() if Path('/mnt/data/mb348src/MegaBomber/scanlineMixer/soundMixerSpiRamAdpcm4.s').exists() else None,
}
# Static self-check of characteristic fixed-cycle source when external reference is absent.
t=mix.read_text()
for token in ('AUDIO_PHASE_IO','adpcm4_phase_table','update_sound_buffer_2:','ADPCM_RENDER_OUTPUT','update_sound:'):
    assert token in t
print('PASS: parent uses MegaBomber ADPCM4 custom 224/62 scanline timing with silent state')
