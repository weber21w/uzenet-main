#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
config=(root/'megalemmings_config.h').read_text()
levels=(root/'levels.c').read_text()
game=(root/'game.c').read_text()
main=(root/'main.c').read_text()
world=(root/'world.c').read_text()

def need(ok,msg):
    if not ok: raise SystemExit('FAIL: '+msg)
need('#define UL_SELECTOR_CACHE_ADDR0       0x0C00u' in config,'selector cache overwrites video repeat buffer')
need('UL_SELECTOR_CACHE_BANK0_BYTES' in config and 'UL_SELECTOR_CACHE_CAPACITY' in config,'selector cache bank layout')
need('total=selectorEntryBytes();' in levels and 'selectorCacheBytes()>UL_SELECTOR_CACHE_CAPACITY' in levels,'selector does not use compact solo directory entries')
need('LEVEL_SELECTOR_CACHE_ENTRY_SIZE' in (root/'levels.h').read_text(),'compact selector-cache format missing')
need('selectorCachedRead' in levels and 'readExact(buf,152u)' in levels and 'readExact(buf,106u)' in levels and 'buf+144u,8u' in levels and 'buf+104u,2u' in levels,'selector cache is not compacting unused stream/palette fields')
need('Levels_CacheSelector' in levels and 'Levels_SelectorCacheReady' in levels,'selector cache API missing')
need('Levels_CacheCompletionBits' in levels and 'Levels_CachedComplete' in levels and 'selectorProgressBytes' in levels,'selector completion tail cache missing')
need('selectorCacheRead' in levels and 'UL_SELECTOR_CACHE_BANK0_BYTES-logical' in levels,'selector cache does not split at bank boundary')
need('if(!buildPreview || !Levels_SelectorCacheReady()) Audio_StopMusic();' in game,'cached selector still stops menu music')
need('displayFrameStartSpiBegin(); reserveKind=1u;' in game,'cached selector still uses long settled SPI reservation')
need('Game_SelectorLoadPending()' in main and 'Game_LoadSelectorCache()' in main,'selector cache is not built behind loading frame')
need('Levels_InvalidateSelectorCache();' in world,'gameplay world does not invalidate borrowed selector cache')
need('LOADING LEVELS' in game,'selector cache loading screen missing')
print('PASS: Pass 42/70/72 compact selector directory+completion tail is SPI-resident, bank-split safe, short-reserved, and invalidated before gameplay')
