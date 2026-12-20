#!/usr/bin/env python3
from pathlib import Path
import hashlib,re,struct,sys
ROOT=Path(__file__).resolve().parents[1]
rt=(ROOT/'audio/m18_pcm_audio.c').read_text()
h=(ROOT/'audio/title_pcm.h').read_text()
ldr=(ROOT/'audio/m18_audio_loader_simple.c').read_text()
main=(ROOT/'RcProAm.c').read_text()
mix=(ROOT/'scanlineMixer/soundMixerVsyncControl.s').read_text().replace('\r\n','\n')
vid=(ROOT/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
mk=(ROOT/'default/Makefile').read_text()
pkg=(ROOT/'audio/title.pcm').read_bytes()

def ok(name,cond):
    if not cond:
        print('FAIL:',name); sys.exit(1)
    print('PASS:',name)

def macro(name):
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+(\d+)(?:U|UL)?\s*$',h,re.M)
    return int(m.group(1)) if m else None

ok('PCM package magic',pkg[:8]==b'M18PCM1\0')
ok('PCM package tail',pkg[-8:]==b'M18PCM1!')
ok('PCM package sector aligned',len(pkg)%512==0)
ok('PCM header file-size constant',macro('M18_PCM_FILE_BYTES')==len(pkg))
ok('262 samples per 60 Hz bank',macro('M18_PCM_SAMPLE_RATE')==15720 and macro('M18_PCM_BANK_SAMPLES')==262)
ok('music loop seam exact',macro('M18_PCM_LOOP_SEAM_DELTA')==0)
mo=macro('M18_PCM_MUSIC_OFFSET'); mn=macro('M18_PCM_MUSIC_SAMPLES')
s0o=macro('M18_PCM_SFX0_OFFSET'); s0n=macro('M18_PCM_SFX0_SAMPLES')
s1o=macro('M18_PCM_SFX1_OFFSET'); s1n=macro('M18_PCM_SFX1_SAMPLES')
ok('music range in package',mo is not None and mn and mo+mn<=len(pkg))
ok('SFX ranges in package',s0o+s0n<=len(pkg) and s1o+s1n<=len(pkg))
ok('runtime is direct PCM, not ADPCM','decode_code' not in rt and 'adpcm_steps' not in rt and 'SpiRamSeqReadU8' in rt)
ok('stock 2x262 ring reused','mix_buf' in rt and 'mix_pos=mix_buf;' in rt and 'mix_bank=0u;' in rt)
ok('rare SPI collision drops time rather than slowing music','music_advance(M18_PCM_BANK_SAMPLES)' in rt)
ok('stock mixer calls only VSync service','call M18AudioVsyncService' in mix)
up=mix[mix.index('update_sound:\n'):]
ok('Pass205 update_sound byte-exact',hashlib.sha256(up.encode()).hexdigest()=='fb4060cc2ac1590152d89e5490dfceff0a5898c18dbfdd837da00f8f87ed9a78')
ok('loader uses PCM package','title_pcm.h' in ldr and 'M18_PCM_FILE_BYTES' in ldr and "'P','C','M','1'" in ldr)
ok('loader chunk raised to 32 sectors','#define M18_LOAD_SECTORS_PER_STEP 32u' in ldr)
load_loop=re.search(r'uint8_t audio_load=M18AudioLoadBegin\(\);(.*?)if\(audio_load!=M18_AUDIO_LOAD_OK\)',main,re.S)
ok('startup copy no longer frame-throttled',load_loop is not None and 'WaitFreshVsync' not in load_loop.group(1))
idle=vid[vid.index('.Lrcp_idle:'):vid.index('/* --------------------------------------------------------------------- */\n/* Pass151:',vid.index('.Lrcp_idle:'))]
ok('loader raster is 24 lines','ldi  r23,24' in idle)
ok('loader raster produces real HSync','call hsync_pulse' in idle and '.Lrcp_loader_scan_line:' in idle)
ok('loader raster is SPI-free','RCP_SPDR_IO' not in idle and 'RCP_SPI_CS' not in idle)
ok('loader uses six-clock 240px solid line','.Lrcp_render_loader_solid_240:' in vid and 'ldi  r18,240' in vid)
ok('Makefile links PCM runtime','m18_pcm_audio.o' in mk and '../audio/title.pcm' in mk)
ok('Makefile no longer links old ADPCM buffered runtime','m18_buffered_audio.o' not in mk and '../audio/title.ad4' not in mk)
print('Pass218 direct-PCM/stock-HSync checks passed.')
