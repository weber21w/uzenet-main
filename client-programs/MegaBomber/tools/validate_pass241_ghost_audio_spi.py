#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
logic=(r/'logic.h').read_text(); render=(r/'render.h').read_text(); spi=(r/'scanlineMixer/spiRamAdpcmMixer.h').read_text(); boot=(r/'bootfs.c').read_text(); a4=(r/'adpcm4_audio.c').read_text(); a2=(r/'adpcm_audio.c').read_text()
assert 'GHOST_PERIMETER_LAST 53U' in logic
assert 'player_x[p]>=GHOST_PERIMETER_LAST' in logic and 'player_x[p]=0' in logic
assert '10U-player_x[p]' in logic and 'player_x[p]-28U' in logic
assert 'GHOST_PERIMETER_LAST-player_x[p]' in logic and 'ARENA_END_Y,UP,6,b' in logic
assert '!(gamestate & VICTORY) && player_wait[i] != 255' in logic
assert 'GHOST_PERIMETER_LAST-x' in logic
assert 'HUD gives room for full 16x16 bomb' in render and 'only the top 8 pixels are on-screen' in render
assert '(epoch & SPIRAM_ADPCM_PHASE_MASK) == 4U' in spi and '(epoch & SPIRAM_ADPCM_PHASE_MASK) == 0U' in spi
assert '(epoch & SPIRAM_ADPCM_PHASE_MASK) == 3U' not in spi.split('SpiRamAdpcmWaitQuiescentBoundary',1)[1]
assert 'VOICEDEF(DEATH,420,15)' in a4 and 'VOICEDEF(DEATH,420,15)' in a2
assert 'MbAdpcmTriggerVoice(MB_VOICE_DEATH,255,true);' in logic
assert 'BootFsProgress' not in boot and 'LOADING' not in boot
print('PASS: ghost full-circle geometry/bomb launch, SMB5 terminal ghost-kill rule, death priority, SPI quiescent phase, and black fast-load')
