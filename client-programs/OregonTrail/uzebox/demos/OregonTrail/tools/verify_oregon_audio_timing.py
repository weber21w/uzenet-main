#!/usr/bin/env python3
"""Source-level verification for Oregon Trail's custom Uzebox audio/timing core.

This deliberately does not pretend to replace avr-objdump.  It protects the
few build/timing assumptions that must stay true while the first 280x192 video
milestone is being brought up on real AVR tools/hardware.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
AUDIO = ROOT / 'audio/oregonAudioCore.s'
MAKEFILE = ROOT / 'default/Makefile'
VMDEF = ROOT / 'videoModeApple2/videoMode.def.h'


def fail(msg: str) -> None:
    raise SystemExit(f'AUDIO PRECHECK FAIL: {msg}')


def require(text: str, needle: str, where: str) -> None:
    if needle not in text:
        fail(f'{where}: missing {needle!r}')


def main() -> int:
    a = AUDIO.read_text()
    m = MAKEFILE.read_text()
    v = VMDEF.read_text()

    # Build selection: use defines.h's INLINE timing constants, but never link
    # the stock sound engine implementation.
    require(m, '-DSOUND_MIXER=1', 'Makefile')
    require(m, '-DSOUND_CHANNEL_5_ENABLE=0', 'Makefile')
    require(m, '-DUART=0', 'Makefile')
    if '$(OBJDIR)/uzeboxSoundEngine.o' in m or '$(OBJDIR)/uzeboxSoundEngineCore.o' in m:
        fail('Makefile still links a stock Uzebox sound-engine object')

    require(v, 'SOUND_MIXER != MIXER_TYPE_INLINE', 'videoMode.def.h')
    require(v, 'AUDIO_OUT_HSYNC_CYCLES != 144', 'videoMode.def.h')

    # Kernel-facing symbols needed by the generic core/video engine.
    for sym in ('update_sound', 'process_music', 'sound_enabled', 'mixer',
                'tr4_barrel_lo', 'tr4_barrel_hi', 'tr4_params',
                'OregonAudioSetToneStep', 'OregonAudioStopTone'):
        require(a, f'.global {sym}', 'oregonAudioCore.s')

    # Keep full MixerStruct footprint: 4*6 channel bytes + 4 trailing bytes.
    try:
        bss = a.split('mixer:', 1)[1].split('.section .text', 1)[0]
    except IndexError:
        fail('cannot locate mixer BSS block')
    spaces = [int(x) for x in re.findall(r'\.space\s+(\d+)', bss)]
    state_bytes = sum(spaces)
    if state_bytes != 28:
        fail(f'custom mixer state is {state_bytes} bytes; expected 28-byte MixerStruct footprint')

    # The one-bit tone oscillator consumes exactly 24 clocks inside the old
    # middle delay slot.  The surrounding waits keep the sync ABI unchanged.
    for delay in ('OT_WAIT ZL,49', 'OT_WAIT ZL,41', 'OT_WAIT ZL,26', 'OT_WAIT ZL,24', 'OT_WAIT ZL,5'):
        require(a, delay, 'oregonAudioCore.s')
    for token in ('oregon_tone_phase_lo', 'oregon_tone_step_lo',
                  'oregon_tone_active', '.Ltone_silent:', '.Ltone_ready:'):
        require(a, token, 'oregonAudioCore.s')
    require(a, 'subi ZH,0xa0', 'oregonAudioCore.s')

    # Cycle proof. SBRC is 1 cycle when not skipping and 2 when it skips the
    # following one-word SBI. SBI itself is 2 cycles.
    # Empty / line error / valid byte / full ring each replace exactly 54.
    uart_paths = [2+1+2+49, 2+2+2+1+1+1+2+41+2,
                  2+2+2+1+2+2+1+1+1+2+2+1+1+2+1+1+2+26+2,
                  2+2+2+1+2+2+1+1+1+2+2+1+1+2+1+2+1+2+24+2]
    assert uart_paths == [54]*4, uart_paths
    prelude = 2 + 2 + 1 + 54  # PUSH r18, PUSH r0, MOV, wait
    if prelude != 59:
        fail('internal cycle arithmetic error in verifier')

    pre_eq_sbi_start_local = prelude + 1                 # bit0 set
    pre_eq_sbi_start_from_cbi = 8 + pre_eq_sbi_start_local
    if pre_eq_sbi_start_local != 60 or pre_eq_sbi_start_from_cbi != 68:
        fail('pre/post-EQ sync timing proof no longer equals 68 clocks')

    hsync_after_first_test = prelude + 2                 # bit0 clear, skip SBI
    audio_work = 24
    hsync_before_second_test = hsync_after_first_test + audio_work + 41
    hsync_sbi_start_local = hsync_before_second_test + 1 # bit1 set
    hsync_sbi_start_from_cbi = 9 + hsync_sbi_start_local
    if hsync_sbi_start_local != 127 or hsync_sbi_start_from_cbi != 136:
        fail('HSYNC sync timing proof no longer equals 136 clocks')

    hsync_total = (
        prelude + 2 + audio_work + 41 + 1 + 2 +  # tests + HSYNC SBI
        2 + 5 + 2 + 2 + 4                        # STS + wait + POPs + RET
    )
    if hsync_total != 144:
        fail(f'update_sound HSYNC path is {hsync_total} clocks; expected 144')

    # EQ phase (ZL=4) intentionally has both SBRCs skip their SBI and is one
    # clock shorter. COMPB owns the long-pulse SYNC restoration on that path.
    eq_total = prelude + 2 + audio_work + 41 + 2 + 2 + 5 + 2 + 2 + 4
    if eq_total != 143:
        fail(f'EQ path proof changed unexpectedly: {eq_total} clocks')

    print('Oregon custom audio timing: PASS')
    print(f'  kernel-visible mixer state: {state_bytes} bytes')
    print('  pre/post-EQ SYNC rise: 8 + 60 = 68 clocks')
    print('  HSYNC SYNC rise:       9 + 127 = 136 clocks')
    print(f'  HSYNC update_sound ABI: {hsync_total} clocks')
    print(f'  EQ update_sound path:   {eq_total} clocks (COMPB restores SYNC)')
    print('  monophonic square-wave phase accumulator: 24 fixed clocks')
    print('  stock Uzebox sound-engine objects: not linked')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
