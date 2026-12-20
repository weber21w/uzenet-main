#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
mk=(ROOT/'default/Makefile').read_text()
defh=(ROOT/'videoModeRcProAm/videoMode.def.h').read_text()
glue=(ROOT/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
    'traditional default/Makefile exists': (ROOT/'default/Makefile').is_file(),
    'release identity rebuilds when metadata changes': '../official-rom.json' in re.search(r'^RcProAm\.o: (.*)',mk,re.M).group(1),
    'project root is RCProAm (case-insensitive)': ROOT.name.casefold()=='rcf1',
    'stock kernel path is ../../../kernel': 'KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel' in mk,
    'custom VIDEO_MODE=0 selected': '-DVIDEO_MODE=0' in mk,
    'custom VIDEO_MODE_PATH selected': '-DVIDEO_MODE_PATH=videoModeRcProAm' in mk,
    'project root include is present': '-I".."' in mk,
    'custom mode def names ASM source': '#define VMODE_ASM_SOURCE "videoModeRcProAm/videoModeCore.s"' in defh,
    'custom mode function selected': '#define VMODE_FUNC sub_video_mode_rcproam' in defh,
    'mixer timing overrides are 224/62': '#define AUDIO_OUT_HSYNC_CYCLES 224' in defh and '#define AUDIO_OUT_VSYNC_CYCLES 62' in defh,
    'local stock VSYNC control mixer is available': 'soundMixerVsyncControl.o' in mk and (ROOT/'scanlineMixer/soundMixerVsyncControl.s').is_file(),
    'MegaBomber ADPCM4 alternate build is available': 'soundMixerSpiRamAdpcm4Vram.o' in mk,
    'SPI RAM assembly is linked': 'spiram.o' in mk,
    'conventional full-frame hsync shell': 'WAIT r16,1345' in glue and ('call hsync_pulse' in glue or 'rcall hsync_pulse' in glue),
    'standard full-frame handoff': 'SYNC_FLAG_VSYNC' in glue and '_SFR_MEM_ADDR(TIFR1)' in glue,
    'smoke-test main exists': (ROOT/'RcProAm.c').is_file(),
    'gameinfo requests SPI RAM': re.search(r'^spiram=(?:2|64)$',(ROOT/'gameinfo.properties').read_text(),re.M) is not None,
    'traditional AVR size summary': 'avr-size -C --mcu=$(MCU)' in mk,
}
failed=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if failed: raise SystemExit(1)
print(f'PASS {len(checks)} build-layout checks')
