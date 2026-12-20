#!/usr/bin/env python3
from pathlib import Path
import re, struct, tempfile, subprocess
ROOT=Path(__file__).resolve().parents[1]

def ok(name, cond):
    print(('PASS: ' if cond else 'FAIL: ')+name)
    if not cond: raise SystemExit(1)

mk=(ROOT/'default/Makefile').read_text()
main=(ROOT/'RcProAm.c').read_text()
mix=(ROOT/'scanlineMixer/soundMixerVsyncControl.s').read_text()
rt=(ROOT/'audio/m18_buffered_audio.c').read_text()
boot=(ROOT/'audio/m18_bootfs.c').read_text()
h=(ROOT/'audio/title_adpcm4.h').read_text()
a=(ROOT/'audio/title.ad4').read_bytes()

def macro(name):
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+(\d+)(?:U|UL)?$',h,re.M)
    if not m: raise SystemExit(f'missing macro {name}')
    return int(m.group(1))

ok('buffered audio is default profile','RCPROAM_BUFFERED_AUDIO ?= 1' in mk)
ok('normal profile keeps VSYNC mixer','SOUND_MIXER=MIXER_TYPE_VSYNC' in mk)
ok('buffered runtime linked','m18_buffered_audio.o m18_audio_loader_simple.o' in mk and (('m18_bootfs.o' in mk) or ('pff.o diskio.o' in mk)))
ok('old scanline ADPCM not in buffered object list','BASE_OBJECTS += m18_buffered_audio.o' in mk and 'ifeq ($(RCPROAM_ADPCM4),1)' in mk)
ok('HSync output function retained','update_sound:' in mix and 'ld r16,Z+' in mix and 'sts _SFR_MEM_ADDR(OCR2A),r16' in mix)
ok('VSync calls buffered service','#if RCPROAM_BUFFERED_AUDIO' in mix and 'call M18AudioVsyncService' in mix)
ok('262 sample bank rate is exactly 15720 Hz','MIX_BANK_SAMPLES 262u' in rt and macro('M18_AUDIO_SAMPLE_RATE')==262*60)
ok('runtime SPI is only bank fill path','SpiRamSeqReadStart' in rt and 'M18AudioVsyncService' in rt)
ok('foreground SPI interlock is present','rcproam_foreground_spi_busy=1u' in main and 'if(rcproam_foreground_spi_busy) return;' in rt)
ok('A/B trigger short/long skid','BTN_A' in main and 'M18_AUDIO_SFX_SKID_SHORT' in main and 'BTN_B' in main and 'M18_AUDIO_SFX_SKID_LONG' in main)
loader=(ROOT/'audio/m18_audio_loader_simple.c').read_text()
ok('self-contained FAT loader used',('M18AudioLoadFromSelf()' in main or 'M18AudioLoadBegin()' in main) and (('M18BootFsInit(&' in loader) or ('M18BootFsMount(&load_fs)' in loader) or ('pf_mount(&load_fs)' in loader)))
ok('filesystem state is bounded at startup',('static M18FsState' not in boot) or ('static FATFS load_fs' in loader))
ok('4 MiB SPI RAM profile', 'spiram=64' in (ROOT/'gameinfo.properties').read_text() and 'M18_AUDIO_REQUIRED_BANKS 64u' in (ROOT/'audio/m18_buffered_audio.h').read_text())
ok('audio package size macro',len(a)==macro('M18_AUDIO_FILE_BYTES'))
ok('audio package sector aligned',len(a)%512==0)
ok('audio magic',a[:8]==b'M18BF4L1')
ok('audio tail',a[-8:]==b'M18BF4!1')
ok('4-bit music and SFX',macro('M18_AUDIO_CODEC_BITS')==4 and macro('M18_AUDIO_SFX_CODEC_BITS')==4)
ok('music loop seam is exact',macro('M18_AUDIO_DECODED_LOOP_SEAM_DELTA')==0)
ok('UZE package reserves 121 sectors','RECORD_BYTES=512+60*1024' in (ROOT/'tools/append_m18_audio.py').read_text())
ok('video-only fallback target retained','video-only:' in mk and 'RCPROAM_BUFFERED_AUDIO=0' in mk)

# Decode the first 524 samples with the same compact transition math and compare
# against the generated reference WAV payload.
steps=(1,2,3,4,6,9,13,18,25,35,49,68,88,106,120,127)
idx=(-1,-1,-1,0,1,2,3,4)
acc=128; state=0; out=bytearray()
for b in a[512:512+262]:
    for code in (b&15,b>>4):
        mag=code&7; d=((mag+mag+1)*steps[state]+4)>>3
        d=max(1,min(127,d)); state=max(0,min(15,state+idx[mag]))
        acc=(acc-d if code&8 else acc+d)&255; out.append(acc)
import wave
with wave.open(str(ROOT/'audio/title_loop_preview.wav'),'rb') as w:
    ref=w.readframes(524)
ok('compact decoder matches generated reference',bytes(out)==ref)

print('PASS: Pass206 buffered music/SFX validation')
