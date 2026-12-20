from pathlib import Path
from PIL import Image
import struct

root=Path(__file__).resolve().parents[1]
img=Image.open(root/'Assets/backgrounds.png')
assert img.size==(240,7*208)
b=(root/'data/amoebax_sd.bin').read_bytes()
magic,version,count,_,_,dir_off,total=struct.unpack_from('<4sBBBBII',b,0)
assert magic==b'AXSD' and version==1 and count==7 and dir_off==16 and total==len(b)
assert len(b)==12308
for i in range(7):
    typ, ident, flags, rsv, off, ln, nt, wh=struct.unpack_from('<BBBBIIHH',b,16+i*16)
    assert typ==1 and ident==i and flags==0 and rsv==0
    assert ln==15*64+30*26 and nt==15 and wh==(30<<8|26)
    payload=b[off:off+ln]
    assert len(payload)==ln
    mp=payload[15*64:]
    assert all(v==24 or v<15 for v in mp)
mk=(root/'default/Makefile').read_text()
sd_h=(root/'amoebax_sd.h').read_text()
assert 'USER_RAM_TILES = 15' in mk and 'SPRITE_RAM_TILES = 9' in mk and '-DRAM_TILES_COUNT=$(RAM_TILES_COUNT)' in mk
assert '-DMAX_SPRITES=0' in mk
assert '-DSPRITES_AUTO_PROCESS=0' in mk
assert '-DSPRITES_VSYNC_PROCESS=0' in mk
render=(root/'amoebax_render.c').read_text()
assert 'RestoreBackground();' in render
assert 'AX_BlitSprite(SPRITE_BANK0' in render
assert 'sprites[i]' not in render
assert '#define AX_SD_BG_USER_TILES 15u' in sd_h
assert '#define AX_SD_SPRITE_RAM_TILES 9u' in sd_h
assert '-DPF_USE_LSEEK=1' in mk
assert 'gconvert ../data/sd/bg$*.gconvert.xml' in mk
assert 'pff.o' in mk and 'diskio.o' in mk
info=(root/'gameinfo.properties').read_text()
assert 'dependency=../data/amoebax_sd.bin' in info
print('amoebax SD background build contract: OK')
