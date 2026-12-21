#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); h=(R/'bootfs.h').read_text(); e=(R/'engine.h').read_text()
g=(R/'gui.h').read_text(); a=(R/'adpcm_audio.c').read_text(); p=(R/'previewstream.c').read_text()
m=(R/'musicstream.c').read_text(); bl=(R/'kernel/bootlib_min.s').read_text(); bh=(R/'kernel/bootlib_min.h').read_text()

assert '#define MB_RESUME_VER  7U' in b and '#define MB_CACHE_LAYOUT_ID     13U' in b
# MAP0-only cold init / recovery / preload.
assert '#if MAP == 0\nstatic u8 BootFsFatInit' in b
assert '#if MAP == 0\n/* MAP0 is the sole owner of SD/FAT initialization' in b
assert '#if MAP == 0\nu8 BootFsLoadBundleAssets(void)' in b
assert '#ifdef MEGABOMBER_ADPCM\n#if MAP == 0\nstatic u8 BootFsAdpcmTailOk' in b
assert 'spi_banks=SpiRamInitGetSize();' in b
# Child state path is restore-only and cannot call FAT_Init/recovery.
child=b[b.index('#else\n    /* Child maps are attach-only.'):b.index('#endif\n}', b.index('#else\n    /* Child maps are attach-only.'))]
assert 'BootFsRestoreState(fs)' in child
for forbidden in ('BootFsFatInit','MBFS_Init','MBFS_HasLoader','SpiRamInitGetSize','BootFsSaveState'):
    assert forbidden not in child, forbidden
# Low-level init wrappers are not assembled for children; traversal/request remain shared.
initblock=bl[bl.index('#if MAP == 0'):bl.index('#endif',bl.index('#if MAP == 0'))]
for sym in ('MBSD_Command','MBSD_Release','MBSD_ReadSector','MBFS_HasLoader','MBFS_Init'):
    assert sym in initblock
for sym in ('MBFS_Read_Sector','MBFS_Next_Sector','MBFS_Select_Root','MBBootld_Request'):
    assert sym in bl[bl.index('#endif',bl.index('#if MAP == 0')):]
assert '#if MAP == 0\nuint8_t MBSD_Command' in bh
# Child startup requires the entire resident image before any consumer runs.
assert '#if MAP != 0' in e and 'FatalLoadBaseRom();' in e
assert 'MB_RESUME_CACHE_ASSETS|MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME' in e
assert 'BootFsSpiRamBanks()<32U' in e
assert 'if(!MbAdpcmReady()) FatalLoadBaseRom();' in e
# Child consumers never call preload APIs.
assert '#if MAP == 0\n    /* MAP0 owns SD/FAT initialization and the only asset preload. */' in p
assert '#if MAP == 0\n    /* MAP0 caches the complete common asset tail exactly once. */' in m
assert '#if MAP == 0\n        ok=BootFsLoadAdpcmSet(source,bytes,base);' in a
assert 'Child ROMs never carry SD/FAT audio reload code.' in a
# Detailed failure strings live only in MAP0; children carry one recovery message.
assert '#if MAP == 0\n/* MAP0 owns cold-start recovery' in g
assert '#else\n/* Child ROMs deliberately contain no SD/FAT recovery' in g
assert 'PSTR("LOAD BASE ROM")' in g
# Child -> child switching remains possible using the inherited FAT geometry.
assert 'u8 BootFsBootBundle(u8 target_map)' in b and 'BootFsGetState(&fs)' in b
assert 'FatalLoadBaseRom();' in g[g.index('if(choice != MAP){'):]
print('PASS: MAP0 alone initializes/repairs/loads persistent data; MAP1..19 validate and attach, while retaining minimal child-to-child chainload')
