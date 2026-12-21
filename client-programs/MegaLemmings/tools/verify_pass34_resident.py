#!/usr/bin/env python3
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
config=(root/'megalemmings_config.h').read_text()
main=(root/'main.c').read_text()
world=(root/'world.c').read_text()
levels=(root/'levels.h').read_text()
audio=(root/'audio.c').read_text()

def req(cond,msg):
    if not cond:
        print('FAIL:',msg,file=sys.stderr); sys.exit(1)

def macro(name):
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+([^/\n]+)',config,re.M)
    req(m is not None,'missing '+name); return m.group(1).strip()

req(macro('UL_WORLD_WIDTH')=='608','world width is not 608')
req(macro('UL_WORLD_HEIGHT')=='200','world height is not 200')
req('World_EnsureViewport(' not in main,'main still contains runtime visual-cache path')
req('World_LoadLevel(' in main,'loading-screen resident world load missing')
req('Audio_PreloadPendingSong()' in main,'gameplay music preload missing')
req('if(!Audio_PreloadPendingSong()) Audio_StopMusic();' in main,'music preload failure can fall back to SD')
req('LEVEL_STREAM_VISUAL_4BPP' in levels and 'MEGALEMMINGS_PACK_VERSION 15u' in levels,'resident UZLP v15 definitions missing')
req('Levels_BeginStream' in world,'world load stream missing')
# All level-stream calls in world.c must be confined to the load/decompress side;
# viewport and collision functions must use SPI only.
for fn in ['World_ReadViewport','World_ProbeSolid','World_HazardAt','World_ExitAt','World_GetHatch']:
    pos=world.find(fn+'('); req(pos>=0,'missing '+fn)
    nxt=world.find('\n}',pos); body=world[pos:nxt+2]
    req('Levels_' not in body and 'DataFile_' not in body and 'pf_' not in body,fn+' touches SD/level stream')
req('UZMU_FLAG_SPI_CACHE' in audio and 'SpiRamReadInto(UL_MUSIC_CACHE_BANK' in audio,'gameplay music is not SPI cached')
print('PASS: Pass 34 fully resident 608x200 world; zero visual SD path during gameplay; gameplay song SPI-preloaded')
