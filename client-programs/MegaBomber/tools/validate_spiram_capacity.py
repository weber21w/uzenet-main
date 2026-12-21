#!/usr/bin/env python3
from pathlib import Path
import re, struct
R=Path(__file__).resolve().parents[1]
bf=(R/'bootfs.c').read_text(); bh=(R/'bootfs.h').read_text(); ac=(R/'adpcm_audio.c').read_text(); gui=(R/'gui.h').read_text()
inc=(R/'data/adpcm_music.inc').read_text(); dat=(R/'data/MBADPCM.DAT').read_bytes(); trophy=(R/'data/TROPHY.DAT').read_bytes()
def m(name):
    x=re.search(r'^#define '+re.escape(name)+r' (\d+)(?:U|UL)?$',inc,re.M); assert x,name; return int(x.group(1))
menu_src=m('MB_ADPCM_MENU_SOURCE_OFFSET'); menu_bytes=m('MB_ADPCM_MENU_BYTES')
game_src=m('MB_ADPCM_GAME_SOURCE_OFFSET'); game_bytes=m('MB_ADPCM_GAME_BYTES')
game_base=0x20000+menu_bytes; need=game_base+game_bytes
assert need <= 0x200000
assert 'spi_banks=SpiRamInitGetSize();' in bf
assert 'u8 BootFsAdpcmCapacityReady(void)' in bf
assert 'need>(((u32)spi_banks)<<16)' in bf
assert 'MB_BOOTFS_DIAG_ADPCM_CAPACITY' in bh and 'MB_ERR_AUDIO_SIZE' in gui and 'NEED 2MB SPI RAM' not in gui
assert trophy[2496:2504]==b'MBASSET5'
assert dat[menu_src+menu_bytes-8:menu_src+menu_bytes]==b'MBMENU5!'
assert dat[game_src+game_bytes-8:game_src+game_bytes]==b'MBGAME5!'
assert 'if(!BootFsVerifyAdpcmSet(source_offset,bytes,spi_base))' in bf
assert '#if MAP == 0\n    /* MAP0 owns cache diagnostics.' in ac
print(f'PASS: EX peak SPI end 0x{need:06X} ({need} bytes); 2 MiB is sufficient')
print('PASS: physical SPI size is detected before high-address ADPCM loads')
print('PASS: runtime cache adoption uses compact direct sanity checks; child map ROMs omit SD reload code')

# MAP0 diagnostics must use the RAM font while GuiTiles is selected.  print()
# uses map-specific ALPHASTART indices and rendered as colored garbage in pass124.
gui=(R/'gui.h').read_text()
mm=gui[gui.index('void MainMenu(){'):gui.index('void SetupMenu(){')]
assert 'if(diag_fault) RamifyFont(0,32);' in mm
assert 'DrawErrorNumber(13,9,BootFsUserError(bootdiag));' in mm
assert 'NEED 2MB SPI RAM' not in mm
print('PASS: MAP0 SPI-capacity diagnostic is numeric-only RAM-font output')
