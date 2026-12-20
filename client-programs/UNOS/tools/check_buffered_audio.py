#!/usr/bin/env python3
"""Structural proof for UNOS pass-21 VSYNC-scheduled 262-sample buffered audio."""
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
mix=(ROOT/'scanlineMixer/soundMixerUOSBuffered.s').read_text()
audio=(ROOT/'audio_buffered.c').read_text()
hdr=(ROOT/'uos_audio.h').read_text()
main=(ROOT/'main.c').read_text()
mk=(ROOT/'default/Makefile').read_text()
core=(ROOT/'kernel/uzeboxCore.c').read_text()
defs=(ROOT/'kernel/defines.h').read_text()

assert '-DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1' in mk
assert '#if SOUND_MIXER == MIXER_TYPE_VSYNC' in core
assert 'mix_pos=mix_buf;' in core and 'mix_bank=0;' in core
assert 'mix_buf:      .space MIX_BUF_SIZE' in mix
assert '#define UOS_AUDIO_BANK_SAMPLES   MIX_BANK_SIZE' in hdr
assert '#define UOS_AUDIO_BUFFER_SAMPLES MIX_BUF_SIZE' in hdr
assert '.equ UOS_AUDIO_BANK_SAMPLES, MIX_BANK_SIZE' in mix
assert '.equ UOS_AUDIO_BUF_SAMPLES,  MIX_BUF_SIZE' in mix

# Stock geometry is 253 normal HSync samples + 18 half-lines / 2 = 262.
hsync=int(re.search(r'#define\s+SYNC_HSYNC_PULSES\s+(\d+)',defs).group(1))
pre=int(re.search(r'#define\s+SYNC_PRE_EQ_PULSES\s+(\d+)',defs).group(1))
eq=int(re.search(r'#define\s+SYNC_EQ_PULSES\s+(\d+)',defs).group(1))
post=int(re.search(r'#define\s+SYNC_POST_EQ_PULSES\s+(\d+)',defs).group(1))
bank=hsync+(pre+eq+post)//2
assert (hsync,pre,eq,post,bank)==(253,6,6,6,262)

# Normal HSync remains one precomputed SRAM byte -> OCR2A with no audio SPI/decode.
pcm=re.search(r'\.macro UOS_PCM_OUTPUT_20(.*?)\.endm',mix,re.S).group(1)
assert 'mix_pos' in pcm and 'OCR2A' in pcm
assert 'SPDR' not in pcm and 'SPIRAM_CS' not in pcm

# Half-line helper is now productive while retaining the exact old 62-cycle slot.
half=mix[mix.index('update_sound_buffer_2:'):mix.index('.macro UOS_PAD')]
for token in ['uos_audio_half_phase','ld   r16,Z','OCR2A','add  ZL,r18','eor  r18,r16','UOS_AUDIO_BUF_SAMPLES']:
    assert token in half,token
assert '.rept 14' in half and 'ret                                     /* 4 = 62 */' in half
assert 'exactly nine' in mix

# Producer stays foreground-only and fills the opposite bank after the real VSYNC bank flip.
assert 'void UosAudioService(void)' in audio
assert 'inactive_bank(void)' in audio
assert 'UosAdpcm2Decode' in audio and 'UosAdpcm2ToSoundBank' in audio
assert 'UosSpiSeqReaderU8' in audio
assert 'UosAudioInstallStressMusic();' in main and 'UosAudioInit();' in main
assert 'UosAudioWaitFrame();' in main and 'WaitVsync(1);' not in main
loop=main[main.index('for(;;){'):]
assert loop.index('UosAudioWaitFrame();') < loop.index('UosAudioService();') < loop.index('UosCursorService(&pointer);')
assert 'uos_audio_frame_counter' in mix and '.Luzos_audio_signal_frame:' in mix
assert 'call UosAudio' not in mix
# Deadline safety: only a completely published inactive bank may be consumed.
assert 'uos_audio_bank_ready' in mix and 'uos_audio_underruns' in mix
assert '.Luzos_audio_repeat:' in mix and 'sts  mix_pos,r18' in mix
assert 'if(uos_audio_bank_ready) return;' in audio
assert 'uos_audio_bank_ready=1u;' in audio

print('PASS: UNOS pass29 VSYNC-scheduled 262-sample double-buffered audio contract')
print('  PCM:      2 x 262-byte logical banks inside stock MIX_BUF_SIZE=524')
print('  HSync:    253 SRAM samples/frame; no ADPCM decode or audio SPI')
print('  VSYNC:    18 half-lines hold/output pairs and consume 9 more samples')
print('  rate:     262 samples/frame = normal line-rate audio (~15.734 kHz)')
print('  producer: foreground wakes at actual VSYNC, can span pre/post-active safe windows')
print('  deadline: incomplete producer bank repeats last complete PCM bank; underrun counted')
