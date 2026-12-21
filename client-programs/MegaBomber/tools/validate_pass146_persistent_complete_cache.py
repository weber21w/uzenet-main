#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); bh=(R/'bootfs.h').read_text(); a=(R/'adpcm_audio.c').read_text(); g=(R/'gui.h').read_text(); e=(R/'engine.h').read_text(); inc=(R/'data/adpcm_music.inc').read_text()

def val(name):
    m=re.search(rf'#define {name} (\d+)UL',inc); assert m,name; return int(m.group(1))
menu=val('MB_ADPCM_MENU_BYTES'); game=val('MB_ADPCM_GAME_BYTES')
end=0x20000+menu+game
assert end==0x17A200 and end<=0x200000
assert 0x200000-end==548352
# Pass149 embeds immediate pre-chainload probes directly in a v7 mailbox in
# unused bank 1, below the ADPCM cache at 0x20000.
assert '#define MB_RESUME_ADDR 0xFFE0U' in b
assert '#define MB_RESUME_LEN  30U' in b
assert '#define MB_RESUME_VER  7U' in b
assert '#define MB_CACHE_PROBE_COUNT   16U' in b
assert 'BootFsCacheProbes(&r[13]);' in b
assert '*adpcm_cache=BootFsValidateResumeCache(r[10],&r[13]);' in b
assert 'BootFsValidateResumeCache(r[10],&r[13])' in b
assert 'BootFsProbeRangeMatches(now,expected,0U,4U)' in b
assert 'BootFsProbeRangeMatches(now,expected,4U,4U)' in b
assert 'BootFsProbeRangeMatches(now,expected,8U,8U)' in b
assert 'BootFsCommitCacheManifest' not in b
# Cold boot still populates both sets; resume leaves GAME active.
assert 'load_set(ADPCM_SET_MENU) && load_set(ADPCM_SET_GAME)' in a
assert 'if(resume_to_game)' in a and 'if(!load_set(ADPCM_SET_GAME))' in a
# Chainload carries common assets + both ADPCM bits; child sanitizes them before use.
assert 'MbAdpcmCacheMask()' in g and 'MB_RESUME_CACHE_ASSETS' in g
assert 'resume_adpcm_cache=BootFsAdoptResumeCache(resume_adpcm_cache)' in e
# Successful validation itself must not initialize FAT.
fn=b[b.index('static u8 BootFsValidateResumeCache'):b.index('#endif',b.index('static u8 BootFsValidateResumeCache'))]
assert 'MBFS_Init' not in fn and 'BootFsGetState' not in fn and 'SpiRamInitGetSize' not in fn
assert 'u8 BootFsAdoptResumeCache(u8 cache_flags);' in bh
print(f'PASS: complete 2 MiB cache end=0x{end:06X}, free={0x200000-end} bytes; v7 direct handoff probes')
