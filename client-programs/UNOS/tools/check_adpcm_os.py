#!/usr/bin/env python3
"""Validate UNOS pass-21 native ADPCM service and 2-bit music stress asset."""
from pathlib import Path
import re,hashlib
ROOT=Path(__file__).resolve().parents[1]
a=(ROOT/'audio_buffered.c').read_text()
h=(ROOT/'uos_audio.h').read_text()
inc=(ROOT/'audio/generated/battle0_adpcm2.inc').read_text()
vm=(ROOT/'uos_vm.c').read_text()
compiler=(ROOT/'tools/compile_vm_benchmark.py').read_text()
main=(ROOT/'main.c').read_text()

for bits in (1,2,4):
    assert f'UosAdpcm{bits}Decode' in h and f'UosAdpcm{bits}Decode' in a
    assert f'UosAdpcm{bits}ToSoundBank' in h and f'UosAdpcm{bits}ToSoundBank' in a
assert 'void UosAdpcmStart' in h and 'accumulator,uint8_t slope' in h
assert 'uint8_t bank,uint16_t addr' in h
assert 'UosAdpcmStart(&music_stream' in a

# Exact Precedent-Scaling adaptation thresholds recovered from dconvert.
assert 's->neutral_count==6u' in a and 's->up_count==3u || s->down_count==3u' in a
assert 's->neutral_count==4u' in a and 's->up_count==2u || s->down_count==2u' in a
assert 's->neutral_count>2u' in a and 's->up_count>3u || s->down_count>3u' in a
assert 's->slope<16u' in a and 's->slope<24u' in a

# Stress asset: 8 seconds @ 15734 Hz, exactly 4 samples/byte at 2 bits.
def num(name):
    m=re.search(rf'#define\s+{name}\s+([0-9]+)',inc); assert m,name; return int(m.group(1))
rate=num('UOS_STRESS_MUSIC_SAMPLE_RATE')
samples=num('UOS_STRESS_MUSIC_SAMPLES')
packed=num('UOS_STRESS_MUSIC_BYTES')
assert rate==15734 and samples==125872 and packed==31468
assert packed*4==samples
vals=bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',inc))
assert len(vals)==packed
assert hashlib.sha256(vals).hexdigest()=='fc7165d5e3ce921a1a5ee54ceedac672172e80ea0ff463010870f09041ab20f7'

# Runtime source is bank 1, so the 128K baseline can hold framebuffer/VM in bank0
# and the full 31,468-byte music excerpt contiguously in bank1.
assert '#define UOS_STRESS_MUSIC_BANK 1u' in a
assert 'if(banks<2u)' in main
assert 'UOS_STRESS_MUSIC_BYTES' in a and 'UosSpiWrite' in a

# One-byte VM native-call family exists for all three bit depths plus stop/status.
for token in ['OP_UOS_ADPCM1_START','OP_UOS_ADPCM2_START','OP_UOS_ADPCM4_START',
              'OP_UOS_AUDIO_STOP','OP_UOS_AUDIO_STATUS']:
    assert token in vm,token
for name,op in [('ADPCM1_START','0xC3'),('ADPCM2_START','0xC4'),('ADPCM4_START','0xC5'),
                ('AUDIO_STOP','0xC6'),('AUDIO_STATUS','0xC7')]:
    assert f"'{name}':{op}" in compiler

# Joypad-only pass: explicit Start+Select toggles the stress stream.
# The system edge is release-armed so startup garbage cannot mute audio.
assert 'UOS_POINTER_SYSTEM' in (ROOT/'input/uos_input.h').read_text()
inp=(ROOT/'input/uos_input.c').read_text()
assert '(pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)' in inp
assert 'system_armed=0u;' in inp and 'else if(!system_armed)' in inp
assert 'KeyboardPoll' not in inp
assert 'UosAudioSetEnabled((uint8_t)!UosAudioIsEnabled())' in main

print('PASS: UNOS pass29 native 1/2/4-bit ADPCM OS-call contract')
print(f'  stress music: {samples} samples / {packed} bytes / {samples/rate:.3f} s')
print(f'  2-bit source bandwidth: {rate/4:.1f} bytes/s')
print('  direct target: inactive 262-sample PCM bank')
print('  VM calls: C3/C4/C5 start 1/2/4-bit; C6 stop; C7 status')
print('  diagnostic: joypad Start+Select toggles music after a released-state arm')

# Startup must relinquish SPI before cursor/framebuffer initialization.
init_start=a.index('void UosAudioInit(void)')
init_end=a.index('void UosAudioService(void)')
init_body=a[init_start:init_end]
assert 'render_current_bank(current);' in init_body
assert 'render_current_bank(next);' in init_body
assert init_body.index('stream_close(&music_stream);') > init_body.index('render_current_bank(next);')
assert 'last_spi_yields' in h and 'uos_spi_yields-yields_before' in a
print('  startup:  sequential music reader closed before framebuffer/cursor SPI use')
print('  stress stats: per-fill SPI/video yields + VSYNC deadline underruns exposed')

assert 'void UosAudioWaitFrame(void)' in a
assert 'UosAudioWaitFrame();' in main
assert 'skip_first_service' not in a
print('  scheduling: producer starts immediately after the real VSYNC bank flip')

# Pass 25 keeps the pass-23 priority rule: audio is serviced around every
# lower-priority foreground subsystem and again after VM-native drawing.
main=(ROOT/'main.c').read_text()
vm=(ROOT/'uos_vm.c').read_text()
assert main.count('UosAudioService();') >= 5
assert main.index('UosAudioService();') < main.index('UosWindowServerService')
assert main.rfind('UosAudioService();') > main.index('UosWindowServerService(&pointer);')
assert 'uos_audio_bank_ready && !yielded' in vm
print('  pass29: audio remains scheduler priority around cursor/window/VM work')
