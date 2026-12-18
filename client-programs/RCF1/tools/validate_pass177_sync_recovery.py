#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
mk=(R/'default/Makefile').read_text()
mode=(R/'videoModeRcProAm/videoMode.def.h').read_text()
main=(R/'RcProAm.c').read_text()
loader=(R/'audio/m18_audio_loader.c').read_text()
mix=(R/'scanlineMixer/soundMixerM18Sync.s').read_text()
checks={
 'default ADPCM package retained':'M18_ADPCM4 ?= 1' in mk,
 'old 224-cycle kernel mixer unlinked':'AUDIO_OBJECTS = soundMixerM18Sync.o' in mk and 'AUDIO_OBJECTS = soundMixerSpiRamAdpcm4Stock.o' not in mk,
 'custom mixer profile':'SOUND_MIXER=MIXER_TYPE_CUSTOM' in mk,
 '135-cycle HSync contract':'AUDIO_OUT_HSYNC_CYCLES=135' in mk and 'AUDIO_OUT_HSYNC_CYCLES != 135' in mix,
 '68-cycle EQ contract':'AUDIO_OUT_VSYNC_CYCLES=68' in mk and 'AUDIO_OUT_VSYNC_CYCLES != 68' in mix,
 'sync tail copied from stable VSYNC shape':'sbrc ZL,1' in mix and 'sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN' in mix,
 'no 524-byte mix buffer':'.space MIX_BUF_SIZE' not in mix and 'mix_buf:' not in mix,
 'loading raster disabled':'M18_LOADING_RASTER ?= 0' in mk,
 'loader never disables rendering':'SetRenderingParameters' not in loader,
 'loader retains 4MB probe':'SpiRamInitGetSize()' in loader,
 'loader retains UZE bundle copy':'M18FSReadSector' in loader and 'SpiRamWriteFrom' in loader,
 'playback deliberately disabled':'#define M18_AUDIO_PLAYBACK 0' in main and 'M18AudioStartLoop();' not in main,
 'normal full raster restored':'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);' in main,
}
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
bad=[k for k,v in checks.items() if not v]
if bad: raise SystemExit(1)
print(f'PASS {len(checks)} pass177 sync-recovery checks')
