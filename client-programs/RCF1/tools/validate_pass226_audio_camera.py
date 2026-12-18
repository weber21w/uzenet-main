#!/usr/bin/env python3
"""Pass226: audio headroom (no clipping/wrap by construction), SFX arm
contract, OCR1A-aware SPI gate, look-ahead camera."""
from pathlib import Path
import re, sys
R=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(R/'tools'))
from adpcm_codec import decode_adpcm4_fast16, decode_precedent
fails=0
def ok(n,c):
    global fails
    print(('PASS ' if c else 'FAIL ')+n); fails+=0 if c else 1
h=(R/'audio/title_adpcm4.h').read_text(); ad=(R/'audio/title.ad4').read_bytes()
au=(R/'audio/m18_adpcm_audio.c').read_text(); sm=(R/'rcproam_spimap.c').read_text()
g=(R/'RcProAm.c').read_text(); mk=(R/'default/Makefile').read_text()
recs=[tuple(map(int,t)) for t in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}',h)]
n=int(re.search(r'M18_ADPCM_SEG_COUNT (\d+)U',h).group(1))
mus=[decode_adpcm4_fast16(ad[o:o+p*4],k) for o,p,k in recs[:n]]
sfx=[decode_precedent(ad[o:o+p*2],2,k) for o,p,k in recs[n:]]
pk=lambda d:max(abs(v-128) for v in d)
wr=lambda d:sum(1 for i in range(1,len(d)) if abs(d[i]-d[i-1])>128)
mp=max(pk(d) for d in mus); sp=max(pk(d) for d in sfx)
print(f'decoded peaks: music {mp}, sfx {sp}, + seg-0 DC 8 = {mp+sp+8}')
ok('music + SFX + 8 <= 127: the mixer sum can never saturate at volume 255', mp+sp+8<=127)
ok('no ADPCM accumulator wrap in music or SFX', sum(wr(d) for d in mus+sfx)==0)
ok('header records the headroom', f'M18_ADPCM_MUSIC_PEAK {mp}U' in h and f'M18_ADPCM_SFX_PEAK {sp}U' in h)
firsts=re.findall(r'\{0x([0-9a-f]{2}),0x([0-9a-f]{2})\}',h)
ok('SFX first pair exported and matches the package', len(firsts)==len(sfx) and all(ad[o]==int(a,16) and ad[o+1]==int(b,16) for (o,_,_),(a,b) in zip(recs[n:],firsts)))
ok('SFX trigger arms pending with a preloaded FIFO (MegaBomber contract)', 'spiram_adpcm_sfx_pending=1u;' in au and 'spiram_adpcm_sfx_fifo[0]=b0' in au and 'rec_off(r)+2u' in au and 'spiram_adpcm_sfx_active=1;' not in au)
ok('SFX volume 255 (headroom is in the data)', 'spiram_adpcm_sfx_pending_volume=255' in au and '192' not in au)
ok('make audio target rebuilds with headroom ceilings', 'build_menu_audio.py' in mk and 'music_peak <= 66' in (R/'tools/build_menu_audio.py').read_text() and 'max(abs(v - 128) for v in decoded) <= 52' in (R/'tools/build_finish_jingle.py').read_text())
ok('SPI gate requires the full-line Timer1 period', 'OCR1A==HDRIVE_CL' in sm)
ok('camera defaults to normal look-ahead and SELECT cycles three modes', 'static uint8_t cam_mode=CAM_MODE_DEFAULT;' in g and 'CAM_MODE_CENTERED 0u' in g and 'CAM_MODE_EXTREME  2u' in g and 'cam_mode=(uint8_t)(cam_mode+1u)' in g and 'cam_mode>CAM_MODE_EXTREME' in g)
ok('normal and extreme camera modes use distinct look-ahead distances', '2u+(c->speed>>4)' in g and '4u+(c->speed>>3)' in g and 'CAM_LEAD_EXTREME_X 80' in g and 'CAM_LEAD_EXTREME_Y 64' in g)
ok('camera lead remains eased toward the racing line', 'RcpLineAhead(' in g and '>>3)' in g and 'lead_pos(phys[local_player].x,cam_lead_x)' in g)
ok('local player skid SFX yield while busy; hard impact replaces current SFX', 'phys[local_player].skid && !was_skidding && !M18AudioSfxBusy()' in g and 'if(phys[local_player].hard_hit || ((hit_mask&(1u<<local_player)) && hit>=24u))' in g and 'M18AudioTriggerSfx(M18_AUDIO_SFX_SKID_LONG)' in g)
ok('only player car issues gameplay SFX calls', g.count('M18AudioTriggerSfx(')==4 and 'AI cars do not issue SFX requests' in g and 'race_prog[local_player].lap' in g)
sys.exit(1 if fails else 0)
