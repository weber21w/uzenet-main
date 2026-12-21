#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text()
h=(R/'bootfs.h').read_text()
g=(R/'gui.h').read_text()
e=(R/'engine.h').read_text()
p=(R/'previewstream.c').read_text()

assert '#define MB_RESUME_LEN  9U' in b
assert 'MB_RESUME_VER' not in b
assert 'MB_CACHE_LAYOUT_ID' not in b
assert 'MB_CACHE_PROBE_COUNT' not in b
assert 'BootFsCacheProbes' not in b
assert 'BootFsAssetCachePresent' in b and 'BootFsAudioCachePresent' in b
assert '#if MB_BOOTFS_COLD_OWNER' in b
assert "r[0]=(u8)(MB_RESUME_TARGET_VALID|target_map);" in b
assert "'M'; r[1]='B'" not in b and 'BootFsResumeCheck' not in b and 'BootFsValidateResumeCache' not in b
assert 'mb_adpcm_menu_tag' not in b and 'mb_adpcm_game_tag' not in b
assert 'BootFsAdpcmVerifyDetail' not in b and 'BootFsAdpcmVerifyDetail' not in h
assert 'MB_ADPCM_VERIFY_' not in h
assert 'hdr[4]!=1' not in p

for old in ('SPI RAM INIT FAIL','NEED 2MB SPI RAM','NEED 4MB SPI RAM','SD CMD0 FAIL','SD CMD59 FAIL',
            'SD ACMD41 FAIL','SD ACMD41 TIMEOUT','SD CMD58 FAIL','SD READ FAIL',
            'NO FAT FILESYSTEM','ASSET VERIFY FAIL','ASSET LOAD FAIL','AUDIO LOAD ERROR',
            'AUDIO VERIFY ERROR','MENU SD HEAD ERROR','GAME SPI TAIL ERROR'):
    assert old not in g, old
assert 'PSTR("ERROR")' not in g
assert 'CompPrintNum(x,y,code);' in g
for code in ('MB_ERR_SPI_INIT','MB_ERR_SPI_SIZE','MB_ERR_BOOTLOADER','MB_ERR_FS_GENERIC',
             'MB_ERR_ASSET_LOAD','MB_ERR_ASSET_CHECK','MB_ERR_AUDIO_SIZE',
             'MB_ERR_AUDIO_LOAD','MB_ERR_AUDIO_CHECK','MB_ERR_CACHE_HANDOFF','MB_ERR_UZENET'):
    assert code in g

# NO_AI must still provide shared direction/grid helpers used by input/logic.
assert '#ifdef MB_DISABLE_AI' in e
for tok in ('BOT_DIR_NONE','BOT_DIR_DOWN','BotPadDir','BotFacingDir','BotFieldX','BotFieldY','BotMapAligned'):
    assert tok in e, tok

print('PASS: numeric error UI, trusted same-bundle handoff with cold-loader-only cache verification, and NO_AI helper stubs')
