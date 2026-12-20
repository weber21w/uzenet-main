#!/usr/bin/env python3
from pathlib import Path
import re, struct
ROOT=Path(__file__).resolve().parents[1]
mk=(ROOT/'default/Makefile').read_text()
defh=(ROOT/'videoModeRcProAm/videoMode.def.h').read_text()
glue=(ROOT/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
mix=(ROOT/'scanlineMixer/soundMixerM18Staged.s').read_text()
run=(ROOT/'audio/m18_staged_audio.c').read_text()
h=(ROOT/'audio/title_staged.h').read_text()
loader=(ROOT/'audio/m18_audio_loader_simple.c').read_text()
main=(ROOT/'RcProAm.c').read_text()
blob=(ROOT/'audio/title.stg').read_bytes()

def ck(name,cond):
    print(('PASS ' if cond else 'FAIL ')+name)
    if not cond: raise SystemExit(1)

ck('staged audio is the default profile','RCPROAM_STAGED_AUDIO ?= 1' in mk)
ck('staged profile uses inline mixer','MIXER_TYPE_INLINE' in mk and 'soundMixerM18Staged.o soundCompat.o' in mk)
ck('hardware-proven 135/68 timing retained', '#define AUDIO_OUT_HSYNC_CYCLES 135' in defh and '#define AUDIO_OUT_VSYNC_CYCLES 68' in defh)
ck('conventional hsync_pulse raster retained','call hsync_pulse' in glue and 'update_sound_rcproam' not in glue)
ck('no private-raster takeover code in staged mixer','sub_video_mode' not in mix and 'RCPROAM_VRAM_FINISH' not in mix)
ck('active mixer has no SPI access',all(x not in mix for x in ('SPDR','SPCR','SPIRAM_CS','PORTA','SpiRam')))
ck('VSync stages through MixSound','MixSound:' in mix and 'jmp M18StageAudioVsyncService' in mix)
ck('normal HSync cycle contract is explicit','AUDIO_OUT_HSYNC_CYCLES != 135' in mix and ('STAGE_PAD 24' in mix or 'STAGE_PAD 26' in mix))
ck('single frame symbol buffers are 253+253 bytes','m18_stage_music_buf[MUSIC_BYTES]' in run and 'm18_stage_sfx_buf[SFX_BYTES]' in run and '[2][MUSIC_BYTES]' not in run)
ck('VSync gates decoder while replacing frame','m18_stage_running=0u;' in run and 'publish_frame' in run)
ck('music and SFX both read only during VSync service','fill_music(music_next_frame)' in run and 'fill_sfx(sfx_id,sfx_next_frame)' in run)
ck('main uses staged loader/runtime','M18StageAudioPrepare()' in main and 'M18StageAudioStart()' in main and 'M18StageAudioTriggerSfx' in main)
ck('loader uses staged image','title_staged.h' in loader and 'M18_STAGED_FILE_BYTES' in loader and "'M','1','8','S','T','G','2'" in loader)
ck('package is sector aligned',len(blob)%512==0)
ck('package magic/tail',blob[:8]==b'M18STG2\0' and blob[-8:]==b'M18STG2!')
vals=struct.unpack_from('<HHHHIIIIIII',blob,8)
rate,spf,mfb,sfb,mframes,moff,f0,s0off,f1,s1off,total=vals
ck('package rate/normal-HSync frame contract',rate==15180 and spf==253 and mfb==253 and sfb==253)
ck('package header offsets sane',moff==512 and 0<moff<s0off<s1off<total==len(blob))
ck('package fits in 4MiB SPI RAM from bank2',0x020000+len(blob)<=0x400000)
ck('video-only fallback remains available','video-only:' in mk and 'RCPROAM_STAGED_AUDIO=0' in mk)
print('PASS Pass215 staged scanline audio validation')
