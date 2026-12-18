#!/usr/bin/env python3
from pathlib import Path
import sys
r=Path(__file__).resolve().parents[1]
mk=(r/'default/Makefile').read_text()
main=(r/'RcProAm.c').read_text()
checks={
 'default bypasses storage':'M18_STORAGE_PRELOAD ?= 0' in mk,
 'gameplay ADPCM disabled':'M18_ADPCM4 ?= 0' in mk,
 'storage switch passed':'-DM18_STORAGE_PRELOAD=$(M18_STORAGE_PRELOAD)' in mk,
 'proven VSYNC mixer restored for default':'AUDIO_OBJECTS = soundMixerVsyncControl.o' in mk and 'SOUND_MIXER=MIXER_TYPE_VSYNC' in mk,
 'loader retained':'AUDIO_OBJECTS += m18_audio_loader.o m18_bootfs.o' in mk,
 'unused runtime omitted by default':'ifeq ($(M18_ADPCM4),1)' in mk and 'm18_adpcm4_runtime.o soundCompat.o' in mk,
 'package still appends audio':'ifeq ($(M18_STORAGE_PRELOAD),1)' in mk and 'append_m18_audio.py' in mk,
 'main loads under storage switch':'#if M18_STORAGE_PRELOAD' in main and 'M18AudioLoadBegin()' in main,
 'no pre-load audio runtime call':main.index('M18AudioLoadBegin()') < main.find('M18AudioEnterLoadMode()', main.index('M18AudioLoadBegin()')) if 'M18AudioEnterLoadMode()' in main else True,
 'one second static hold':'for(uint8_t hold=0;hold<60u;hold++) WaitFreshVsync();' in main,
 'separate storage test target':'storage-test:' in mk and 'M18_STORAGE_PRELOAD=1 M18_LOADING_RASTER=1 M18_ADPCM4=0 all' in mk,
}
failed=False
for n,v in checks.items():
 print(('PASS' if v else 'FAIL'),n)
 failed |= not v
sys.exit(1 if failed else 0)
