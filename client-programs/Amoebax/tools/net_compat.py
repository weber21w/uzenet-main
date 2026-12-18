"""Fingerprint prototype rules/assets independently of paths and timestamps."""
from pathlib import Path
import zlib
root=Path(__file__).resolve().parents[1]
names=['amoebax_game.c','amoebax_game.h','amoebax_netplay.c','amoebax_netplay.h',
       'amoebax_network.c','data/amoebax_audio.bin','data/amoebax_sd.bin','data/amoebax_tiles.c']
crc=0
for name in names:
    crc=zlib.crc32(name.encode()+b'\0',crc)
    crc=zlib.crc32((root/name).read_bytes(),crc)
out=root/'data/amoebax_net_compat.h'
text='/* Generated rules/assets identity. */\n#define AX_NET_COMPAT 0x%08xUL\n' % crc
if not out.exists() or out.read_text()!=text: out.write_text(text)
print('Amoebax event prototype compatibility: %08x' % crc)
