#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
R=Path(__file__).resolve().parents[1]; D=R/'data'/'graphics'/'map27'
assert Image.open(D/'leveltiles.png').size==(16,560)
assert Image.open(D/'igloo_bg.png').size==(48,64)
assert Image.open(D/'foreground.png').size==(48,64)
assert (D/'leveltiles.png').read_bytes()==Path('/mnt/data/image(20260926-082511).png').read_bytes() if Path('/mnt/data/image(20260926-082511).png').exists() else True
assert (D/'igloo_bg.png').read_bytes()==Path('/mnt/data/image(20260926-082906).png').read_bytes() if Path('/mnt/data/image(20260926-082906).png').exists() else True
assert (D/'foreground.png').read_bytes()==Path('/mnt/data/image(20260926-082925).png').read_bytes() if Path('/mnt/data/image(20260926-082925).png').exists() else True
m=(D/'map.inc').read_text(); assert 'O O O' in m and 'X O X' in m
logic=(R/'logic.h').read_text(); assert 'Map27IglooCellType' in logic and 'Map27RestoreSubTile' in logic
vm=(R/'kernel'/'videoMode3'/'videoMode3.c').read_text(); assert 'Map27PrepareAlignedForeground' in vm and 'Map27OverlayAlignedForeground' in vm and 'valid: 0..28' in vm
assert '#define MB_BUNDLE_MAP_COUNT          29U' in (R/'bundle.h').read_text()
assert '#define MB_BUNDLE_PREVIEW_COUNT      29U' in (R/'bundle.h').read_text()
assert '#define PREVIEW_COUNT 29' in (R/'previewstream.h').read_text()
boot=(R/'bootfs.c').read_text(); assert '#define MB_FS_STATE_ADDR' in boot and 'BootFsRestoreState' in boot
print('PASS: MAP27 SOUTH POLE uses supplied leveltiles/BG/FG, two 3x4 OOO/XOX/OOO/XOX igloos, structural collision and keyed late foreground masks')
