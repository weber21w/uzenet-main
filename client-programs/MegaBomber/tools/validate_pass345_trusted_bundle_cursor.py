#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text()
e=(R/'engine.h').read_text()
m=(R/'main.c').read_text()
g=(R/'gui.h').read_text()
assert '#if MB_BOOTFS_COLD_OWNER\n/* Find an exact uppercase' in b
assert 'BootFsSaveState(fs);\n    return 1;\n}\n#endif\n\nstatic u8 BootFsSkipSectors' in b
assert '#if MB_BOOTFS_COLD_OWNER\n    if(!BootFsOpenBundle(&fs)) goto done;\n#endif' in b
assert 'return 1U;' in b and 'Common assets are therefore an invariant' in b
assert '#if MB_BOOTFS_COLD_OWNER\n    bundle_assets_ready=1;\n#endif' in b
assert 'u8 preview_init_ok=PreviewStreamInit();' not in e
assert 'if(!MbAdpcmReady()) FatalLoadBaseRom();' not in e
assert 'u8 cache=MB_RESUME_CACHE_ASSETS;' in m
assert 'BootFsBundleAssetsReady()?MB_RESUME_CACHE_ASSETS:0' not in g
assert 'ProcessSprites();\n      WaitFreshVsync();' in m
print('PASS: child ROMs trust persisted bundle-start FAT cursor/assets; foreground manual pre-VSync scheduling remains intact')
