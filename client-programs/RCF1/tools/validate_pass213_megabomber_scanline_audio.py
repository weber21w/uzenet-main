#!/usr/bin/env python3
from pathlib import Path
import re, sys
R=Path(__file__).resolve().parents[1]
mk=(R/'default/Makefile').read_text()
h=(R/'rcproam_spivram_mode.h').read_text()
c=(R/'rcproam_spivram_mode.c').read_text()
g=(R/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
r=(R/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
m=(R/'scanlineMixer/soundMixerSpiRamAdpcm4Vram.s').read_text()
main=(R/'RcProAm.c').read_text()
ah=(R/'audio/title_adpcm4.h').read_text()
ad=(R/'audio/title.ad4').read_bytes()

def need(cond,msg):
    if not cond:
        print('FAIL:',msg); sys.exit(1)
    print('PASS:',msg)

need('RCPROAM_ADPCM4 ?= 1' in mk,'scanline ADPCM4 is the default profile')
need('-DSOUND_MIXER=MIXER_TYPE_INLINE' in mk,'inline MegaBomber mixer selected')
need('soundMixerSpiRamAdpcm4Stock.o soundMixerSpiRamAdpcm4Vram.o' in mk,
     'stock blank + private VRAM mixer objects linked')
# Buffered source may remain in tree as a historical fallback, but must not be linked.
audio_obj=re.search(r'AUDIO_OBJECTS\s*=\s*soundMixerSpiRamAdpcm4Stock\.o(.+?)\nelse',mk,re.S)
need(audio_obj and 'm18_buffered_audio.o' not in audio_obj.group(0),'VBlank PCM renderer is not linked')
need('call update_sound_rcproam' in g and 'rcall rcproam_vm_render_scanline_hot' in g,
     'active lines use fused audio + precomputed hot-row renderer')
need(('WAIT r16,1267' in g) or ('WAIT r16,1207' in g),'first active HSync phase compensates private-mixer setup')
need('subi r20,(RCPROAM_VM_VISIBLE_LINES+1)' in g,'manual HSync count is returned to kernel sync_pulse')
need('#define RCPROAM_VM_EDGE_BYTES         (RCPROAM_VM_SCAN_ROWS*16u)' in h,
     '25-row edge-pixel cache is declared')
need('uint8_t rcproam_vm_edge_pixels[RCPROAM_VM_EDGE_BYTES];' in c,
     'edge-pixel cache has storage')
need('ldi  r18,lo8(rcproam_vm_edge_pixels)' in r and 'add  r6,r20' in r,
     'frame prime seeds persistent edge cursor')
need('movw ZL,r6' in m and 'ld   r16,Z+' in m and 'ld   r17,Z+' in m,
     'mixer consumes the two precomputed edge pixels in SPI wait window')
need('RCPROAM_VRAM_BEGIN' in m and 'RCPROAM_VRAM_FINISH' in m,
     'private mixer pre-arms map SPI and publishes row state')
need('wait_foreground_spi_slot' in main and 'spiram_adpcm_spi_transaction_open' in main,
     'blank-time foreground map reads handshake with audio SPI')
need('M18AudioStartLoop();' in main and 'M18AudioTriggerSfx(M18_SFX_SKID_SHORT)' in main,
     'looping music and skid SFX runtime are enabled')
need(re.search(r'#define M18_AUDIO_SAMPLE_RATE\s+15180U',ah) is not None,
     'audio assets retain MegaBomber 15180 Hz rate')
need(ad[:8]==b'M18AD4L2' and ad[-8:]==b'M18AD4!2','scanline audio package magic/tail match runtime')
need(len(ad)%512==0,'audio package remains sector aligned')
need('RCPROAM_VM_RAM_TILES 36' in h or '#define RCPROAM_VM_RAM_TILES 36' in h,
     'proven 36-tile sprite pool retained')
print('PASS: Pass213 MegaBomber scanline-audio integration')
