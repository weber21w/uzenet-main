#!/usr/bin/env python3
"""Pass221 regression checks for the fused ADPCM + SPI-VRAM raster."""
from pathlib import Path
import re, sys
R=Path(__file__).resolve().parents[1]
fails=0
def ok(name,cond):
    global fails
    print(('PASS ' if cond else 'FAIL ')+name)
    if not cond: fails+=1
stock=(R/'scanlineMixer/soundMixerSpiRamAdpcm4Stock.s').read_text()
vram=(R/'scanlineMixer/soundMixerSpiRamAdpcm4Vram.s').read_text()
hot=(R/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
glue=(R/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
hdr=(R/'audio/title_adpcm4.h').read_text()
mlut=(R/'scanlineMixer/generated/spiram_adpcm4_music_lut.inc').read_text()
alut=(R/'scanlineMixer/generated/spiram_adpcm4_aux_lut.inc').read_text()
ok('stock ABI ZL=1 path raises SYNC (pre/post-eq)', re.search(r'\.L4_eq_path:\s*(/\*.*?\*/\s*)?ADPCM_PAD 44\s*sbi SYNC_IO,SYNC_PIN',stock,re.S) is not None)
ok('kernel process_music reaches MbAdpcmVsyncService', re.search(r'process_music:\s*jmp MbAdpcmVsyncService',stock) is not None)
ok('real music LUT (not .rept placeholder)', '.rept' not in mlut and mlut.count('.byte')==16)
ok('real aux LUT (not .rept placeholder)', '.rept' not in alut and alut.count('.byte')>=64)
segs=[(int(a),int(b),int(c)) for a,b,c in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}',hdr)]
nseg=int(re.search(r'M18_ADPCM_SEG_COUNT (\d+)',hdr).group(1))
ok('music refill counts are 4-byte quads (samples == pairs*8)', all(c==b*8 for a,b,c in segs[:nseg]))
ok('private visible-line mixer entry pads 9 (136-clock HSync)', re.search(r'update_sound_rcproam:\s*/\*.*?\*/\s*set\s*push r21\s*clr r1.*?ADPCM_PAD 9',vram,re.S) is not None or re.search(r'update_sound_rcproam:.*?set\s*push r21\s*clr r1.*?ADPCM_PAD 9\n',vram,re.S) is not None)
ok('three-way read phases in both mixers', vram.count('RCP_READ_PHASE spiram')==3 and stock.count('RCP_READ_PHASE spiram')==3)
ok('hot renderer zeroes r24 and preserves X in fused build', re.search(r'#if RCPROAM_ADPCM4\s*/\*.*?\*/\s*push r24\s*clr  r24.*?push r26\s*push r27\s*#endif',hot,re.S) is not None)
ok('renderer tail restores r27/r26/r24', re.search(r'pop  r27\s*pop  r26\s*pop  r24',hot) is not None)
ok('final visible line inlines hsync_pulse', re.search(r'\.Lrcp_fused_done:.*?cbi  _SFR_IO_ADDR\(SYNC_PORT\),SYNC_PIN\s*ldi  ZL,2\s*rjmp \.\s*call update_sound',glue,re.S) is not None)
ok('porch compensates shared mixer tail and ROM HUD entry', all(s in glue for s in ('WAIT r19,68','WAIT r19,65','WAIT r19,44','WAIT r19,26','.Lrcp_hud_no_wrap:')))
sys.exit(1 if fails else 0)
