#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); h=(R/'bootfs.h').read_text(); e=(R/'engine.h').read_text()
a=(R/'adpcm4_audio.c').read_text(); i=(R/'intro_main.c').read_text(); mk=(R/'default'/'Makefile').read_text()

def need(c,m):
    if not c: raise SystemExit('FAIL: '+m)

need('#define MB_RESUME_LEN  9U' in b,'handoff is not compact 9-byte form')
need('#define MB_RESUME_TARGET_VALID    0x20U' in h and '#define MB_RESUME_TARGET_MAP_MASK 0x1fU' in h,'target VALID/map-bit split missing')
need('r[0]=(u8)(MB_RESUME_TARGET_VALID|target_map);' in b and 'target&MB_RESUME_TARGET_VALID' in b,'one-shot valid target is not written/read')
for dead in ('BootFsResumeCheck','BootFsValidateResumeCache','MB_FS_STATE_MAGIC_ADDR','MB_FS_STATE_SUM_ADDR','BootFsStateChecksum','MB4BITEX','mb_ex_adpcm_signature'):
    need(dead not in b+a+mk,dead+' still present in gameplay/build path')
need("r[0]='M'" not in b and "r[1]='B'" not in b,'old MBRS handoff signature remains')
need('spi_banks=r[' not in b,'child still inherits SPI bank count')
need('BootFsSpiRamBanks()<MB_ADPCM4_SPI_REQUIRED_BANKS' not in e,'engine still rechecks child SPI capacity')
need('BootFsSpiRamBanks()' not in e,'gameplay engine still queries SPI size')
need('#ifdef MEGABOMBER_INTRO\n if(BootFsSpiRamBanks()<MB_ADPCM4_SPI_REQUIRED_BANKS' in a,'INTRO capacity check was removed')
need('Child ROMs trust the title loader' in a and 'MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME|' in a,'child ADPCM cache is not reconstructed from trusted preload')
need('static void BootFsRestoreState' in b and 'BootFsRestoreState(fs);\n    return 1;' in b,'saved FAT geometry is not direct/trusted')
need('BootFsAssetCachePresent()' in b and 'BootFsAudioCachePresent(' in b,'cold title verification was removed')
need('if(!BootFsAdpcmCapacityReady()) return 0;' in b and 'if(BootFsSpiRamBanks()<INTRO_SPI_REQUIRED)' in i,'cold title no longer enforces SPI capacity')
need('if(!resume) FatalLoadBaseRom();' in e,'invalid/direct child boot no longer falls back to BASE')
print('PASS: child ROMs use 9-byte trust-based one-shot handoff, direct FAT-state restore, and no redundant SPI/cache/signature rechecks')
print('PASS: title ROM retains cold SPI sizing and loaded-cache verification')
