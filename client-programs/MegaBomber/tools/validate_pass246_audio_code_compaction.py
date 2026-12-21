#!/usr/bin/env python3
from pathlib import Path
import re, subprocess, tempfile, sys
R=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(R/'tools'))
from adpcm_assets import decode_pcm,trim_edges,align8,AUX_TAIL_SAMPLES,SFX_SOURCES,VOICE_SOURCES
from adpcm_codec import encode_precedent,decode_precedent
assert AUX_TAIL_SAMPLES==16
ids=(R/'adpcm_sfx_ids.h').read_text(); logic=(R/'logic.h').read_text(); gui=(R/'gui.h').read_text()
for dead in ('TELEPORT2','SB5_81'):
    assert f'MB_SFX_{dead}' not in ids
    assert f'SFXDEF({dead},' not in (R/'adpcm4_audio.c').read_text()
assert (R/'data/sfx/teleport2.wav').exists() and (R/'data/sfx/sb5-81.wav').exists()
# Every resident aux clip ends centered enough that shortening the old 20 ms
# blanket tail cannot create a hard end step.
for base,items in [(R/'data/sfx',SFX_SOURCES),(R/'data/voice',VOICE_SOURCES)]:
    for key,fn in items:
        raw=align8(trim_edges(decode_pcm(base/fn),True,AUX_TAIL_SAMPLES),True)
        enc=encode_precedent(raw,2); dec=decode_precedent(enc,2,len(raw))
        assert max(abs(x-128) for x in dec[-8:])<=3,(key,dec[-8:])
# Dedicated title is still one-shot but no longer stores its multi-second
# near-digital source tail.
inc=(R/'data/adpcm4_music.inc').read_text()
def m(n): return int(re.search(r'^#define\s+'+re.escape(n)+r'\s+(\d+)',inc,re.M).group(1))
assert m('MB_ADPCM4_TITLE_LOOP_FROM')==255
assert m('MB_ADPCM4_TITLE_TOTAL_SAMPLES') < 22*15180
assert m('MB_ADPCM4_SFX_COUNT')==16
# Setup/menu compaction.
assert 'u8 teams = playerteams;' in gui and 'u8 teams[4];' not in gui
assert 'playerslots=(u8)(ptype[0] | (ptype[1]<<2) | (ptype[2]<<4) | (ptype[3]<<6));' in gui
assert 'SetSlot(' not in logic and 'playerslots = 0x54U;' in (R/'engine.h').read_text()
assert ('setup_adjust=LeftDown(0)?-1:(RightDown(0)?1:0)' in gui or 's8 setup_adjust=(pressed&BTN_LEFT)?-1:1;' in gui)
assert 'for(u8 slot=0;slot<4;slot++,mask>>=1)' in gui
ps=(R/'previewstream.c').read_text()
assert ps.count("'A','C','E','L','N','O','T','U','Z'")==1
print('PASS pass246: orphan aux removed, resident aux tails centered/trimmed, title tail trimmed, setup/title code compacted')
