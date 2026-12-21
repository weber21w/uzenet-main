#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
video=(root/'video.c').read_text()
game=(root/'game.c').read_text().replace('__attribute__((noinline)) ', '')
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()

def need(v,m):
    if not v: raise SystemExit('FAIL: '+m)

# Every foreground operation that owns the display SPI RAM must publish the
# renderer reservation, including the formerly-unprotected 3 KiB backing copy.
copy=video[video.index('if (displayBackingDirty) {'):video.index('#endif',video.index('if (displayBackingDirty) {'))]
need(copy.index('displaySpiReserved = 1;') < copy.index('displaySpiRamWriteRangeSafe(') < copy.index('displaySpiReserved = 0;'),
     'display backing copy is not enclosed by the no-SPI scanout reservation')

# Repeat scanout uses the stock kernel transaction prologue.
repeat=asm[asm.index('bumble_spi_line:'):asm.index('bumble_spi_pixels:')]
need('call  SpiRamSeqReadStart' in repeat,'repeat renderer still has a private SPI read prologue')

# Failure to construct the 591-entry cache must fall back to one direct preview
# rather than making the optional accelerator a boot/menu gate.
load=game[game.index('u8 Game_LoadSelectorCache(void)'):game.index('u16 Game_LevelIndex(void)')]
need('cached=Levels_CacheSelector' in load,'selector cache attempt missing')
need('else Levels_InvalidateSelectorCache();' in load,'failed selector cache not invalidated')
need('ok=refreshLevelMeta(levelIndex,1u);' in load,'uncached preview fallback missing')
need('if(cached) Audio_SetScene(AUDIO_SCENE_MENU,0);' in load,
     'direct selector fallback incorrectly restarts SD-streamed menu music')
find=game[game.index('static void selectorFindIncomplete'):game.index('static void restoreProfileLevel')]
need('if(!Levels_SelectorCacheReady()){ selectorMove(direction); return; }' in find,
     'uncached selector skip navigation does not degrade safely')
print('PASS: Pass 83 hardware fallback verification')
print('  3 KiB display backing copy: protected by scanout SPI reservation')
print('  repeat scanout: stock kernel sequential-read prologue')
print('  selector bulk-cache failure: direct metadata/text/preview fallback')
