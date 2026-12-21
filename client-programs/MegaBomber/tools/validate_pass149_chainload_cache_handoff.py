#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); a=(R/'adpcm_audio.c').read_text(); g=(R/'gui.h').read_text()
assert '#define MB_RESUME_ADDR 0xFFE0U' in b
assert '#define MB_RESUME_LEN  30U' in b and '#define MB_RESUME_VER  7U' in b
assert 'BootFsCacheProbes(&r[13]);' in b
assert '*adpcm_cache=BootFsValidateResumeCache(r[10],&r[13]);' in b
# Independent regions: assets 4 probes, menu 4, game 8.
for x in [
    'BootFsProbeRangeMatches(now,expected,0U,4U)',
    'BootFsProbeRangeMatches(now,expected,4U,4U)',
    'BootFsProbeRangeMatches(now,expected,8U,8U)']:
    assert x in b
# No stale cold-boot manifest remains in the handoff path.
assert 'BootFsCommitCacheManifest' not in b and 'BootFsValidateCacheManifest' not in b
# Fallback render suppression begins only after FAT state is established; it still covers the expensive seek/copy.
assets=b[b.index('u8 BootFsLoadBundleAssets'):b.index('#ifdef MEGABOMBER_ADPCM', b.index('u8 BootFsLoadBundleAssets'))]
adpcm=b[b.index('u8 BootFsLoadAdpcmSet'):b.index('u8 BootFsBootBundle', b.index('u8 BootFsLoadAdpcmSet'))]
assert assets.index('BootFsGetState(&fs)') < assets.index('fast=BootFsFastRenderBegin();')
assert adpcm.index('BootFsGetState(&fs)') < adpcm.index('fast=BootFsFastRenderBegin();')
assert 'SetRenderingParameters(FIRST_RENDER_LINE,0);' in b
# Cold boot caches both sets. Pass164 child ROMs require both resident sets and
# never repair a missing region from SD. MAP0 retains the original loaders.
assert 'else if(load_set(ADPCM_SET_MENU) && load_set(ADPCM_SET_GAME))' in a
assert 'if(resume_to_game)' in a and 'if(!load_set(ADPCM_SET_GAME))' in a
assert '#if MAP == 0\n        ok=BootFsLoadAdpcmSet(source,bytes,base);' in a
assert 'Child ROMs never carry SD/FAT audio reload code.' in a
assert 'MbAdpcmCacheMask()' in g
print('PASS: v7 chainload handoff validates regions independently; MAP0 owns reload while child maps are attach-only')
