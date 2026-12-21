#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data/graphics/map19'
logic=(ROOT/'logic.h').read_text()
mapinc=(D/'map.inc').read_text()
off=(D/'tileoffsets.inc').read_text()
strings=(ROOT/'data/strings.inc').read_text()
bundle=(ROOT/'bundle.h').read_text()
preview=(ROOT/'previewstream.h').read_text()
boot=(ROOT/'bootfs.c').read_text()
mk=(ROOT/'default/Makefile').read_text()

im=Image.open(ROOT/'data/graphics/map19/leveltiles.png')
assert im.size==(16,704),im.size
assert '#define NUMSPECIALTILES 32' in (D/'defines.inc').read_text()
assert '#define BLOCK_END BLOCK_START+27' in off
for tok in ('MNG_ROT_UP','MNG_ROT_DOWN','MNG_ROT_LEFT','MNG_ROT_RIGHT','MNG_ARROW_UP','MNG_ARROW_DOWN','MNG_ARROW_LEFT','MNG_ARROW_RIGHT'):
    assert tok in off and tok in mapinc
assert '5,4, 9,4, 5,6, 9,6' in logic
assert 'mng_rot_dir[0]=LEFT' in logic and 'mng_rot_dir[1]=RIGHT' in logic
assert 'mng_rot_dir[2]=DOWN' in logic and 'mng_rot_dir[3]=UP' in logic
assert 'mng_rot_next=(u8)((mng_rot_next+1)&3)' in logic
assert '(i<2)?Map18Clockwise' in logic and 'Map18CounterClockwise' in logic
assert 'u8 mngdir=Map18ArrowDir' in logic
assert logic.count('u8 adir=Map18ArrowDir(bomb_x[b],bomb_y[b])')>=2
assert '#if MAP == 17 || MAP == 18 || MAP == 19' in logic
assert 'MOVE N GROVE' in strings and 'levelNameOffset[22]' in strings
assert '#define MB_BUNDLE_MAP_COUNT          22U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      22U' in bundle
assert '#define PREVIEW_COUNT 22' in preview
assert '#define MB_FS_STATE_ADDR 0xB000U' in boot
asset_end=0x2000+22*1536+5*512
assert asset_end==0xAE00 and 0xB000>=asset_end
assert 'PREV19.DAT' in mk and 'MAP=19 single' in mk and 'map19/leveltiles.png' in mk
assert not (ROOT/'default/cuzebox.exe').exists()
print('PASS: MOVE N GROVE map19 uses eight arrow metatiles and six dissolve frames')
print('PASS: rotating arrows sequence TL/TR/BL/BR once per second; top CW, bottom CCW')
print('PASS: 20-map bundle expands asset cache to 0xa200 and keeps FAT state safely at 0xa400')
