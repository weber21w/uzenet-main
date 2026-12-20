#!/usr/bin/env python3
"""Structural proof for UNOS pass-6 VBlank-prefetched ADPCM4 audio."""
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
mix=(ROOT/'scanlineMixer/soundMixerUzeOSAdpcm4.s').read_text()
state=(ROOT/'adpcm4_test_state.c').read_text()
hdr=(ROOT/'audio_test.h').read_text()
main=(ROOT/'main.c').read_text()
mode=(ROOT/'videoModeUzeOS/videoModeUzeOS.def.h').read_text()

# Video and audio regions must not overlap in the 64K bank used by this proof.
def macro_int(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+([^\s/]+)',text,re.M)
    assert m, name
    return int(m.group(1).rstrip('uU'),0)
fb_stride=macro_int(mode,'UZEOS_FB_STRIDE')
fb_h=macro_int(mode,'UZEOS_SCREEN_H')
audio_addr=macro_int(hdr,'UOS_AUDIO_SPI_ADDR')
audio_bytes=macro_int(hdr,'UOS_AUDIO_RING_BYTES')
assert fb_stride*fb_h <= audio_addr
assert audio_addr+audio_bytes <= 0x10000

# The hot compressed-audio path must not touch external SPI or chip select.
active=mix.split('/* Active-raster compressed-audio source.',1)[1].split('/* UzeOS framebuffer SPI pre-arm.',1)[0]
assert 'SPDR_IO' not in active
assert 'SPIRAM_CS_IO' not in active
assert '.balign 256' not in mix
assert 'uzos_audio_ring: .space 256' in mix
assert 'uzos_audio_read_index: .space 1' in mix
assert 'ADPCM_PAD 5' in active
assert active.count('subi ZL,lo8(-(uzos_audio_ring))') == 2
assert active.count('sbci ZH,hi8(-(uzos_audio_ring))') == 2
assert active.count('sts  uzos_audio_read_index,r16') == 2
assert active.count('sts  spiram_adpcm_spi_fetch0,r19') == 1
assert active.count('sts  spiram_adpcm_spi_fetch1,r18') == 1

# Pass 5's jitter regression was a one-cycle loss in the ACTUAL bodies.
# SBRS skips the RJMP in 2 clocks when actual, while idle takes 3 clocks;
# therefore ACTUAL must remain one clock longer: SEEK 74/73, READ 91/90.
seek_actual=re.search(r'\.macro SEEK_ACTUAL POS(.*?)\.endm',active,re.S).group(1)
seek_idle=re.search(r'\.macro SEEK_IDLE(.*?)\.endm',active,re.S).group(1)
read_actual=re.search(r'\.macro READ_ACTUAL POS(.*?)\.endm',active,re.S).group(1)
read_idle=re.search(r'\.macro READ_IDLE(.*?)\.endm',active,re.S).group(1)
assert 'ADPCM_PAD 6' in seek_actual and re.search(r'^\s*nop\s*/\* 74 total:',seek_actual,re.M)
assert 'ADPCM_PAD 6' in seek_idle and not re.search(r'^\s*nop\b',seek_idle,re.M)
assert 'ADPCM_PAD 5' in read_actual
assert 'ADPCM_PAD 23' in read_idle

# VBlank service must fetch the packed source from SPI RAM; startup installs it.
assert 'SpiRamReadInto(UOS_AUDIO_SPI_BANK,UOS_AUDIO_SPI_ADDR' in state
assert 'void MbAdpcmVsyncService(void)' in state
assert 'UosAudioInstallTestTone();' in main
assert 'UosAudioInit();' in main

# Extract and validate the 16-byte packed tone. It is deliberately a closed
# cycle of the same fast16 codec used by MegaBomber: decoder returns to the
# exact initial state/accumulator, so ring wrap requires no predictor reset.
seed_block=re.search(r'uos_audio_seed\[UOS_AUDIO_SEED_BYTES\]\s*=\s*\{(.*?)\};',state,re.S)
assert seed_block
seed=[int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{1,2})',seed_block.group(1))]
assert len(seed)==16
steps=(1,2,3,4,6,9,13,18,25,35,49,68,88,106,120,127)
adj=(-1,-1,-1,0,1,2,3,4)
st=0
acc=128
samples=[]
for byte in seed:
    for code in (byte&15,byte>>4):
        mag=code&7
        delta=((2*mag+1)*steps[st]+4)//8
        delta=max(1,min(127,delta))
        if code&8: delta=-delta
        st=max(0,min(15,st+adj[mag]))
        acc=(acc+delta)&255
        samples.append(acc)
assert len(samples)==32
assert (st,acc)==(0,128),(st,acc)
assert max(samples)-min(samples)>=80

print('PASS: UNOS pass6 VBlank ADPCM4 + constant-cycle selector contract')
print(f'  framebuffer: 0x0000..0x{fb_stride*fb_h-1:04x}')
print(f'  audio SPI:   0x{audio_addr:04x}..0x{audio_addr+audio_bytes-1:04x}')
print('  active HSync audio source: AVR SRAM only (no external SPI/CS access)')
print('  VBlank: 256-byte SPI-RAM -> AVR-SRAM compressed-audio prefetch')
print(f'  tone cycle: {len(samples)} samples, state/accumulator closes exactly, span={max(samples)-min(samples)}')
