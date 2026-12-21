#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text()
assets=b[b.index('u8 BootFsLoadBundleAssets'):b.index('#ifdef MEGABOMBER_ADPCM', b.index('u8 BootFsLoadBundleAssets'))]
adpcm=b[b.index('u8 BootFsLoadAdpcmSet'):b.index('u8 BootFsBootBundle', b.index('u8 BootFsLoadAdpcmSet'))]
for fn in (assets,adpcm):
    assert fn.index('BootFsGetState(&fs)') < fn.index('BootFsFastRenderBegin()')
assert 'SetRenderingParameters(FIRST_RENDER_LINE,0);' in b
assert 'SD/FAT initialization needs the normal video/VSync timing' in b
assert not (R/'default/cuzebox.exe').exists()
print('pass157 FAT-before-fast-render / no cuzebox.exe: PASS')
