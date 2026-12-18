#!/usr/bin/env python3
from pathlib import Path
import re, struct
root=Path(__file__).resolve().parents[1]

def rd(p): return (root/p).read_text()
def ok(name, cond):
    if not cond: raise SystemExit('FAIL '+name)
    print('PASS '+name)

h=rd('rcproam_spivram_mode.h')
defh=rd('videoModeRcProAm/videoMode.def.h')
glue=rd('videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s')
core=rd('videoModeRcProAm/videoModeRcProAmSpiVram.s')
vmc=rd('videoModeRcProAm/videoMode.c')
main=rd('RcProAm.c')
mk=rd('default/Makefile')
loader=rd('audio/m18_audio_loader_simple.c')
audio=rd('audio/m18_adpcm_audio.c')
vrammix=rd('scanlineMixer/soundMixerSpiRamAdpcm4Vram.s')
stockmix=rd('scanlineMixer/soundMixerSpiRamAdpcm4Stock.s')
adh=rd('audio/title_adpcm4.h')

ok('224x192 mode geometry', '#define RCPROAM_VM_VISIBLE_W_PX       224u' in h and '#define SCREEN_TILES_H 28' in defh and '#define FRAME_LINES 192' in defh)
ok('28/29 visible and scan columns', '#define RCPROAM_VM_VISIBLE_COLS       28u' in h and '#define RCPROAM_VM_SCAN_COLS          29u' in h)
ok('fused 224/62 mixer timing', '#define AUDIO_OUT_HSYNC_CYCLES 224' in defh and '#define AUDIO_OUT_VSYNC_CYCLES 62' in defh)
ok('visible lines call private fused mixer', 'call update_sound_rcproam' in glue and 'call rcproam_vm_render_scanline_hot' in glue)
# Pass221: porch re-derived from cycle-exact emulator measurement (the old
# static budget below claimed 1820 but the linked line measured 1822).
ok('balanced HUD porch before absolute renderer call', re.search(r'call update_sound_rcproam.*?\.Lrcp_hud_porch_done:.*?call rcproam_vm_render_scanline_hot',glue,re.S) is not None)
ok('first-HSync alignment (pass221 measured)', 'WAIT r16,1268-9' in glue)
ok('fused frame starts only on first render line', 'first_render_line' in glue)
ok('zero-active-line ADPCM loader raster', re.search(r'\.Lrcp_idle:\s*#if RCPROAM_ADPCM4.*?clr\s+r1\s*ret',glue,re.S) is not None)
ok('loader no longer waits on unpublished VSync flag', 'WaitVsync(1)' not in loader and 'ClearVsyncFlag();' not in loader)
ok('renderer width loops are 28 aligned / 27 fine', core.count('ldi  r23,28') >= 3 and core.count('ldi  r23,27') >= 4)
ok('legal staged edge pointer load', 'ldi  ZL,lo8(rcproam_vm_edge_pixels)' in core and 'movw r6,ZL' in core and 'ldi  r6,' not in core and 'ldi  r7,' not in core)
ok('400-byte precomputed edge cache', '#define RCPROAM_VM_EDGE_BYTES (RCPROAM_VM_SCAN_ROWS*8u*2u)' in h and 'RcProAmVmBuildEdgePixels();' in vmc)
ok('fused mixer pre-arms VRAM', '.macro RCPROAM_VRAM_BEGIN' in vrammix and '.macro RCPROAM_VRAM_FINISH' in vrammix and 'out  SPDR_IO,r20' in vrammix)
ok('audio and VRAM share fixed visible-line schedule', 'RCPROAM_VRAM_BEGIN' in vrammix and 'RCPROAM_VRAM_FINISH' in vrammix and 'sbi SYNC_IO,SYNC_PIN' in vrammix)
fn=re.search(r'static void read_map_id_run\(.*?\n\}',main,re.S).group(0)
# Pass224: the map moved to SPI RAM; foreground reads go through the
# HSync-window gate (RcpMapRead), never raw SpiRam* calls.
ok('foreground map reads only through the HSync-gated RcpMapRead', 'RcpMapRead(' in fn and 'SpiRam' not in fn)
ok('default build is fused ADPCM', 'RCPROAM_ADPCM4 ?= 1' in mk and 'RCPROAM_BUFFERED_AUDIO ?= 0' in mk)
ok('both stock and VRAM ADPCM mixer objects linked', 'soundMixerSpiRamAdpcm4Stock.o soundMixerSpiRamAdpcm4Vram.o' in mk)
ok('runtime state replaces old stub', 'm18_adpcm_audio.o' in mk and 'adpcm4_runtime_stub.o' not in re.search(r'ifeq \(\$\(RCPROAM_ADPCM4\),1\)(.*?)else',mk,re.S).group(1))
ok('UZE appends packed ADPCM image', '--audio ../audio/title.ad4' in mk and 'title.pcm --output' not in mk)
ok('standard AVR size report retained', 'avr-size -C --mcu=$(MCU) $(TARGET)' in mk)
ok('startup does not deadlock waiting for ready=0 VSync', 'M18AudioPlayMusic(0u);' in main and 'M18AudioPrepare();\n    WaitFreshVsync();' not in main)
ok('4 MiB SPI profile retained', '#define M18_AUDIO_REQUIRED_BANKS  64u' in rd('audio/m18_adpcm_audio.h'))
ok('music runtime is 4-bit scanline state, not PCM ring', 'spiram_adpcm_music_adpcm_state' in audio and 'mix_buf' not in audio)
ok('stock mixer supplies blank-line HSync and VSync service', '.global update_sound' in stockmix and 'jmp MbAdpcmVsyncService' in stockmix)

m=re.search(r'#define M18_ADPCM_SAMPLE_RATE (\d+)U',adh); rate=int(m.group(1))
m=re.search(r'#define M18_ADPCM_FILE_BYTES (\d+)UL',adh); nbytes=int(m.group(1))
m=re.search(r'#define M18_ADPCM_SEG_COUNT (\d+)U',adh); segs=int(m.group(1))
ok('full-quality 15180 Hz ADPCM metadata with eight SFX records', rate==15180 and segs>0 and 0<nbytes<=0x160000 and nbytes%512==0 and '#define M18_ADPCM_SFX_COUNT 8U' in adh)
b=(root/'audio/title.ad4').read_bytes()
ok('packed ADPCM size/magic/tail', len(b)==nbytes and b[:8]==b'M18AD4L3' and b[-8:]==b'M18AD4!3')
ok('packed image sector aligned', len(b)%512==0)
# all generated music pair counts fit the 16-bit scanline refill ABI
pairs=[int(x) for x in re.findall(r'\{\d+UL,(\d+)U,\d+UL\}', re.search(r'#define M18_ADPCM_SEGMENT_INIT \\\n(.*?)#define M18_ADPCM_SFX_INIT',adh,re.S).group(1))]
ok('all music segments fit 16-bit pair count', len(pairs)==segs and max(pairs)<=65535)

# Basic preprocessor structure audit for the modified frame glue.
stack=[]
for no,line in enumerate(glue.splitlines(),1):
    t=line.strip()
    if re.match(r'#if(?:n?def)?\b',t): stack.append([no,False])
    elif t.startswith('#else'):
        if not stack or stack[-1][1]: raise SystemExit(f'FAIL preprocessor nesting at line {no}')
        stack[-1][1]=True
    elif t.startswith('#elif'):
        if not stack or stack[-1][1]: raise SystemExit(f'FAIL preprocessor nesting at line {no}')
    elif t.startswith('#endif'):
        if not stack: raise SystemExit(f'FAIL extra #endif at line {no}')
        stack.pop()
ok('frame glue preprocessor nesting', not stack)
print('PASS Pass220 fused ADPCM/VRAM architecture checks')
