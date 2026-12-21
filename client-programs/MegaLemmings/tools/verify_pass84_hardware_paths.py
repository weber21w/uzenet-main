#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()
vid=(root/'video.c').read_text()
game=(root/'game.c').read_text().replace('__attribute__((noinline)) ', '')

def need(v,m):
    if not v: raise SystemExit('FAIL: '+m)

# Ordinary completed frames must refresh the repeat buffer during active scanout,
# avoiding a 3072-byte foreground copy on every frame.
dispatch=asm[asm.index('bumble_dispatch_from_hud:'):asm.index('bumble_spi_line:')]
need('rjmp  bumble_sram_line' in dispatch, 'new frames are not routed to SRAM+SPI renderer')
need('.extern displayBackingDirty' in asm and 'sts   displayBackingDirty, r16' in asm,
     'active SRAM+SPI renderer does not retire backing-dirty state')
need('call  SpiRamSeqWriteStart' in asm[asm.index('bumble_sram_line:'):asm.index('bumble_sram_pixels:')],
     'SRAM+SPI path does not use stock sequential-write prologue')
need('WAIT  r16, 18' in asm[asm.index('bumble_sram_line:'):asm.index('bumble_sram_pixels:')],
     'stock write-start phase compensation missing')
need('WAIT  r16, (370 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES - NETWORK_LINE_CYCLES)' in asm,
     'SRAM final-line dirty-clear timing compensation missing')

# Foreground full-buffer write remains only as the exceptional repair path for a
# frame that had to scan with SPI reserved.
need('volatile uint8_t displayBackingDirty;' in vid, 'backing-dirty flag not exported to renderer')
copy=vid[vid.index('if (displayBackingDirty) {'):vid.index('#endif',vid.index('if (displayBackingDirty) {'))]
need(copy.count('displaySpiRamWriteRangeSafe(')==1, 'exceptional backing repair missing/duplicated')

# On AVR, do not run the 591-entry cache attempt before the direct selector read.
load=game[game.index('u8 Game_LoadSelectorCache(void)'):game.index('u16 Game_LevelIndex(void)')]
host=load[load.index('#ifdef MEGALEMMINGS_HOST'):load.index('#endif')]
need('Levels_CacheSelector' in host, 'host cache regression coverage removed')
after=load[load.index('#endif')+len('#endif'):]
need('Levels_CacheSelector' not in after, 'AVR selector can still enter bulk cache path')
need('cached=0u;' in host and 'Levels_InvalidateSelectorCache();' in host,
     'AVR direct-selector branch missing')
need('ok=refreshLevelMeta(levelIndex,1u);' in load, 'direct first preview missing')

print('PASS: Pass 84 hardware path verification')
print('  ordinary frame: SRAM scanout + in-line SPI backing refresh')
print('  3 KiB foreground copy: exceptional reserved-frame repair only')
print('  AVR SOLO: skips 591-entry bulk cache and reads first preview directly')
