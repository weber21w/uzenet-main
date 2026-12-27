#!/usr/bin/env python3
"""Static and scheduler checks for ASTROEX's four-byte scanline SPI mixer.

This validator proves the resource geometry, decoder LUT, and byte-level refill
cadence.  It intentionally does not claim hardware cycle proof: the final
224-cycle HSync timing must still be confirmed with the real avr-gcc build and
on Uzebox hardware.
"""
from __future__ import annotations
from collections import deque
from pathlib import Path
import re
import sys

root = Path(sys.argv[1] if len(sys.argv) > 1 else '..').resolve()
audio = (root/'audioEx/astro_ex_audio.c').read_text()
mixer = (root/'customMixer/soundMixerSpiRamAdpcm.s').read_text()
make = (root/'default/Makefile').read_text()
padtool = (root/'tools/prepare_ex_pcm.py').read_text()
cfg = (root/'data/sd-resource-gen.cfg').read_text()
lut = (root/'customMixer/generated/spiram_adpcm_lut.inc').read_text()
sync_header = (root/'customMixer/spiRamAdpcmMixer.h').read_text()

errors=[]
def need(c,m):
    if not c: errors.append(m)

need('ex_score_first_pair[2]' in audio and 'ex_menu_click_first_pair[2]' in audio and
     'ex_menu_blip_first_pair[2]' in audio,
     'resident SFX initial pairs must be cached in six SRAM bytes')
need('AstroExCacheResidentPair(ASTRO_EX_SCORE_ADDR' in audio and
     'AstroExCacheResidentPair(ASTRO_EX_MENU_CLICK_ADDR' in audio and
     'AstroExCacheResidentPair(ASTRO_EX_MENU_BLIP_ADDR' in audio,
     'all resident SFX initial pairs must be cached before runtime playback')
need('AstroExPauseScanlineSpiForSfx' not in audio,
     'resident SFX start must not seize or abort the scanline SPI producer')
# The SFX prefill body itself must consume only the cached pair, not SPI RAM.
prefill = audio[audio.index('static u8 AstroExPrefillSfx'):audio.index('static void AstroExCacheResidentPair')]
need('SpiRamSeqRead' not in prefill and 'first_pair[0]' in prefill and 'first_pair[1]' in prefill,
     'runtime SFX prefill must be SPI-free and use the cached first pair')

need('SpiRamAdpcmScanlineEpoch' in sync_header and 'SpiRamAdpcmWaitNextScanline' in sync_header and
     'SpiRamAdpcmWaitSpiRamWindow' in sync_header,
     'generic scanline epoch / foreground SPI-window helpers are missing')
need('GPIOR2 & SPIRAM_ADPCM_EPOCH_MASK' in sync_header,
     'scanline epoch must expose the 4-bit GPIOR2 counter')

# Architecture / memory contract.
need('.space MIX_BUF_SIZE' not in mixer and '.global mix_buf' not in mixer,
     'scanline mixer still allocates the old PCM mix_buf')
need('MIX_BUF_SIZE' not in audio and 'volatile u8 mix_buf' not in audio and 'u8 mix_buf[' not in audio,
     'EX C backend still declares the old PCM mix_buf')
need('volatile u8 spiram_adpcm_music_fifo[2]' in audio,
     'music queue must be exactly two packed bytes')
need('volatile u8 spiram_adpcm_sfx_fifo[2]' in audio,
     'SFX queue must be exactly two packed bytes')
need('spiram_adpcm_spi_fetch0: .space 1' in mixer and 'spiram_adpcm_spi_fetch1: .space 1' in mixer,
     'two transient SPI pair latches are required')
need('astro_spiram_restore' not in make and 'uzeboxVideoEngineEx' not in make,
     'custom SPI Mode-3 restore path is still linked')
need('-DRTLIST_ENABLE=0' not in make and '-DSPRITES_VSYNC_PROCESS=0' not in make,
     'stock Mode-3 restore defaults are still overridden')
need(make.count('-DRAM_TILES_COUNT=16 -DMAX_SPRITES=8') >= 2,
     'BASE/EX RAM-tile budget changed unexpectedly')
need('-DUART=2' in make,
     'Uzenet builds must retain UART=2')
need('-DSOUND_MIXER=MIXER_TYPE_CUSTOM' in make and '-DSOUND_MIXER=0' not in make,
     'EX must select the kernel custom mixer type')
need('-DAUDIO_OUT_HSYNC_CYCLES=224' in make and '-DAUDIO_OUT_VSYNC_CYCLES=82' in make,
     'EX must advertise the custom mixer actual HSync/VSYNC cycle requirements')

# Resource pair alignment. dconvert transform 6 consumes 4 PCM samples/byte;
# padding to 8 samples therefore guarantees every compressed stream has an
# even packed-byte count and can be fetched only in pairs.
need('(-len(data)) & 7' in padtool and 'data[-1:] * pad' in padtool,
     'PCM padder must repeat final sample to an 8-sample boundary')
for name in ('intro','title','play0','play1','score','menu-click','menu-blip'):
    need(f'../data/generated_pcm/{name}.raw,0,0,6,NULL,' in cfg,
         f'{name} must use padded PCM with transform 6')
raw_sizes = {
    'intro': 60893, 'title': 458507, 'play0': 424839, 'play1': 495744,
    'score': 13509, 'menu-click': 645, 'menu-blip': 1876,
}
for name,n in raw_sizes.items():
    packed = ((n + 7) & ~7) // 4
    need((packed & 1) == 0, f'{name} packed size is not pair aligned')

# Timing/scheduler structure contract.
need('ldi  ZL, lo8(spiram_adpcm_lut)' in mixer and 'add  ZL, r18' in mixer and 'adc  ZH, r1' in mixer,
     'ADPCM page lookup must add the full linked LUT base plus state')
need('.rept 2' in mixer, 'ADPCM page decoder must retain exact 30-cycle padding')
need('SPIRAM_ADPCM_DECODE_HEAD' in mixer and 'SPIRAM_ADPCM_DECODE_TAIL' in mixer,
     'split ADPCM decoder missing')
need('SPIRAM_ADPCM_SEEK_ACTUAL' in mixer and 'SPIRAM_ADPCM_READ_ACTUAL' in mixer and
     'SPIRAM_ADPCM_COMMIT_PAIR' in mixer,
     'seek/read/pair-commit pipeline missing')
need('SPIRAM_ADPCM_UART_RX' in mixer and 'SPIRAM_ADPCM_UART_TX' in mixer and
     'cbi  _SFR_IO_ADDR(DDRA), 7' in mixer,
     'UzeNet UART service with PA7 release is missing from custom mixer')
need(not re.search(r'(?m)^\s*rjmp\s+\.\s*(?:/\*.*\*/)?$', mixer),
     'mixer contains AVR rjmp-dot infinite-loop padding')
need('brne 49f' in mixer and 'rjmp 50f' in mixer,
     'phase-3 music long conditional was not rewritten into AVR-range-safe form')
need('lds  r16, uart_tx_head' in mixer and 'lds  r1, uart_tx_head' not in mixer,
     'UART TX must preserve zero-register invariant while servicing the ring')
need('SPIRAM_ADPCM_MUSIC_READY' in mixer and 'SPIRAM_ADPCM_SFX_READY' in mixer,
     'per-voice refill eligibility checks missing')
need('SPIRAM_ADPCM_MUSIC_PHASE3_POST' in mixer and 'SPIRAM_ADPCM_MUSIC_PHASE7_PRE' in mixer and
     'SPIRAM_ADPCM_SFX_PHASE3_PRE' in mixer and 'SPIRAM_ADPCM_SFX_PHASE7_POST' in mixer,
     'packed-byte boundary handlers missing')
for phase in range(8):
    need(f'spiram_adpcm_phase{phase}:' in mixer, f'scheduler phase {phase} missing')
need('andi r17, 15' in mixer, 'GPIOR2 must advance as a 4-bit scanline epoch')
need(mixer.count('    jmp spiram_adpcm_phase') == 16,
     'scanline-epoch dispatch must contain sixteen range-safe absolute JMP entries')
need('lsl  r16' in mixer and 'rjmp 98f' not in mixer,
     'two-word JMP table must double the index without the old padding branch')
need('pm(spiram_adpcm_phase_table)' in mixer,
     'GNU AVR phase-table program-memory addressing missing')
need('32 + 95 + 2 + 37 + 41 + 17 = 224' in mixer,
     'source-level 224-cycle timing equation missing')
need('#if AUDIO_OUT_HSYNC_CYCLES != 224' in mixer and '#if AUDIO_OUT_VSYNC_CYCLES != 82' in mixer,
     'custom mixer compile-time cycle contract missing')
need('sts  _SFR_MEM_ADDR(OCR2A), r20' in mixer,
     'OCR2A must use STS on ATmega644 extended I/O')
need('_SFR_IO_ADDR(OCR2A)' not in mixer and not re.search(r'(?m)^\s*out\s+[^,]*OCR2A', mixer),
     'OCR2A is outside AVR IN/OUT range; do not access it with OUT')
need('GPIOR2 = 4;' in audio,
     'music must start at phase 4 for the pair cadence')
need('spiram_adpcm_music_fifo_valid = 2U;' in audio and
     'spiram_adpcm_sfx_fifo_valid = 3U;' in audio,
     'initial queue masks changed unexpectedly')
need('spiram_adpcm_music_refill_pairs' in audio and 'spiram_adpcm_sfx_refill_pairs' in audio and
     'spiram_adpcm_music_pair_terminal' in audio and 'spiram_adpcm_sfx_pair_terminal' in audio,
     'pair-count/terminal metadata missing')

# Rebuild the complete reachable precedent-scaling decoder graph and compare
# byte-for-byte with the generated flash LUT.
def step(st, code):
    slope, up, down, neutral = st
    delta=0
    if code&2:
        delta += slope; up += 1; down=0
    else:
        delta -= slope; down += 1; up=0
    if code&1:
        delta += slope//2; up += 1; down=0
    else:
        delta -= slope//2; down += 1; up=0
    neutral += 1
    if neutral == 4:
        up=down=neutral=0
        if slope>2: slope-=1
    if up==2 or down==2:
        up=down=neutral=0
        if slope<16: slope+=1
    return delta,(slope,up,down,neutral)

states=[(2,0,0,0)]; idx={states[0]:0}; q=deque(states); rows=[]
while q:
    st=q.popleft(); row=[]
    for code in range(4):
        delta,nxt=step(st,code)
        if nxt not in idx:
            idx[nxt]=len(states); states.append(nxt); q.append(nxt)
        row.extend((delta & 0xff, idx[nxt]))
    rows.append(row)
need(len(states)==195, f'ADPCM state graph changed unexpectedly ({len(states)} states)')
lut_bytes=[]
for line in lut.splitlines():
    m=re.search(r'\.byte\s+([^;]+)',line)
    if m:
        lut_bytes.extend(int(x.strip(),0) for x in m.group(1).split(','))
need(len(lut_bytes)==2048, f'page-oriented ADPCM LUT must be 2048 bytes, got {len(lut_bytes)}')
expected=[]
for code in range(4):
    expected.extend([rows[state][code*2] for state in range(len(states))] + [0]*(256-len(states)))
    expected.extend([rows[state][code*2+1] for state in range(len(states))] + [0]*(256-len(states)))
need(lut_bytes==expected, 'generated page-oriented ADPCM LUT does not exactly match decoder transition graph')
need('.balign 256, 0' not in lut, 'ADPCM LUT should not depend on absolute 256-byte linker alignment')
need(r'lds  r18, \STATE' in mixer and 'ldi  ZL, lo8(spiram_adpcm_lut)' in mixer and
     'add  ZL, r18' in mixer and 'adc  ZH, r1' in mixer and 'add  ZH, r17' in mixer,
     'decoder must add full linked LUT base, state, and code-page offset')
need(not re.search(r'lds\s+r18,\s*\\STATE\s*\n\s*lsl\s+r18\s*\n\s*lsl\s+r18\s*\n\s*lsl\s+r18', mixer),
     'decoder still contains the old 8-bit state*8 LUT-address overflow')

# Exercise the exact generated page layout as the AVR decoder addresses it.
# This compares the C transition graph against the page lookup over a long,
# deterministic code stream and deliberately reaches state indices above 31.
state=0
seen_high=False
seed=0x5a
for _ in range(50000):
    seed=((seed*109)+89)&0xff
    code=seed&3
    delta,nxt=step(states[state],code)
    base=code*512
    lut_delta=lut_bytes[base+state]
    if lut_delta>=128: lut_delta-=256
    lut_next=lut_bytes[base+256+state]
    need(lut_delta==delta and lut_next==idx[nxt],
         f'page LUT transition mismatch at state={state} code={code}')
    state=lut_next
    seen_high |= state>31
need(seen_high, 'decoder equivalence stream never exercised state >31')

# Byte-level model of the eight-phase producer/consumer schedule.  It models
# valid masks, pair terminal tags, music looping, and deferred SFX activation.
class Music:
    def __init__(self, total_pairs: int, loop: bool):
        assert total_pairs >= 2
        self.active=True
        self.loop=loop
        self.valid=0b10                 # initial byte1 is slot1
        self.pair_terminal=False        # initial pair cannot be terminal here
        self.current_end=False
        self.loop_reset=False
        self.total_pairs=total_pairs
        self.refill_pairs=total_pairs-1
        self.fetch=False
        self.under=0
        self.loops=0

    def phase(self,p):
        if p==0:
            self.fetch = self.active and self.valid==0 and self.refill_pairs>0
        elif p==2 and self.fetch:
            self.valid=0b11
            self.pair_terminal=(self.refill_pairs==1)
            self.refill_pairs-=1
            self.fetch=False
        elif p==3 and self.active:
            if self.current_end:
                if self.loop:
                    self.current_end=False
                    self.loops += 1
                else:
                    self.active=False
                    return
            if self.valid & 1:
                self.valid &= ~1
                self.current_end=False
                self.loop_reset=self.pair_terminal and self.loop
            else:
                self.under+=1
        elif p==5 and self.loop_reset:
            # Phase 4 resets the byte address; phase 5 restores pair count.
            self.refill_pairs=self.total_pairs
            self.loop_reset=False
        elif p==7 and self.active:
            if self.valid & 2:
                self.valid &= ~2
                self.current_end=self.pair_terminal
            else:
                self.under+=1

class Sfx:
    def __init__(self,total_pairs:int):
        assert total_pairs >= 1
        self.active=False
        self.pending=True
        self.valid=0b11
        self.pair_terminal=(total_pairs==1)
        self.current_end=False
        self.refill_pairs=total_pairs-1
        self.fetch=False
        self.under=0
        self.finished=False

    def phase(self,p):
        if p==3 and self.active:
            if self.valid & 2:
                self.valid &= ~2
                self.current_end=self.pair_terminal
            else:
                self.under+=1
        elif p==4:
            self.fetch=self.active and self.valid==0 and self.refill_pairs>0
        elif p==6 and self.fetch:
            self.valid=0b11
            self.pair_terminal=(self.refill_pairs==1)
            self.refill_pairs-=1
            self.fetch=False
        elif p==7:
            if self.active:
                if self.current_end:
                    self.active=False
                    self.finished=True
                    return
                if self.valid & 1:
                    self.valid &= ~1
                    self.current_end=False
                else:
                    self.under+=1
            elif self.pending:
                self.pending=False
                self.active=True
                if self.valid & 1:
                    self.valid &= ~1
                else:
                    self.under+=1

# Long simultaneous stream: music must loop repeatedly while an SFX traverses
# many refill pairs without either queue underflowing.
for music_pairs in (2,3,7,64):
    for sfx_pairs in (1,2,3,11,65):
        m=Music(music_pairs,True); s=Sfx(sfx_pairs)
        phase=4
        for _ in range(100000):
            # Ordering mirrors the assembly where phase-3 SFX boundary is pre-
            # edge and music boundary is post-edge; phase-7 is the opposite.
            s.phase(phase)
            m.phase(phase)
            phase=(phase+1)&7
        need(m.under==0, f'music pair scheduler underflowed (pairs={music_pairs})')
        need(s.under==0, f'SFX pair scheduler underflowed (pairs={sfx_pairs})')
        need(m.loops>0, f'music loop did not cycle (pairs={music_pairs})')
        need(s.finished, f'SFX did not terminate (pairs={sfx_pairs})')

# Non-loop music should terminate cleanly without requesting a nonexistent pair.
for music_pairs in (2,3,11,64):
    m=Music(music_pairs,False); phase=4
    for _ in range(4096):
        m.phase(phase); phase=(phase+1)&7
        if not m.active: break
    need(m.under==0 and not m.active,
         f'non-loop music did not terminate cleanly (pairs={music_pairs})')

if errors:
    for e in errors: print('ERROR:',e)
    raise SystemExit(1)

print('Astrostack scanline audio validation passed:')
print(f'- exact ADPCM state LUT: {len(states)} states / {len(lut_bytes)} flash bytes; full u8 state index preserved')
print('- persistent compressed queue: 2 music + 2 SFX bytes; old 524-byte PCM bank absent')
print('- pair-aligned resources: every dconvert stream has an even packed-byte length')
print('- modeled 8-phase music/SFX producer cadence: zero queue underflows')
print('- stock Mode 3 SRAM restore path retained; NETPLAY UART service retained')
print('- source timing contract is 224 HSync / 82 pre/post-EQ cycles; hardware timing remains to be verified')
