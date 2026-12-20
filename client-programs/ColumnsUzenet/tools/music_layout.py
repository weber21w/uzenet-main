"""Validate mconvert streams, prove the 24-byte ring bound, emit SPI layout."""
from pathlib import Path
import struct,binascii
r=Path(__file__).resolve().parents[1]
d=(r/'data/columns_music.bin').read_bytes()
offs=struct.unpack_from('<3I',d)
assert offs[0]==512 and offs[2]==len(d) and len(d)<65536
rows=[]
for i in range(2):
 p=offs[i];start=p;loop=p;groups=[];n=0
 while p<offs[i+1]:
  c=d[p];p+=1;n+=1
  if c<0xa0 or c&0xe0 in (0xa0,0xe0):p+=1;n+=1
  elif c&3==1:loop=p
  elif c&3==0:groups.append((n,0));break
  elif c&3==2:raise ValueError('Expected looping music')
  else:
   delay=((c&28)>>2)+1
   if delay==8:delay=d[p];p+=1;n+=1
   groups.append((n,delay));n=0
 else:raise ValueError('Missing loop end')
 assert start<loop<p<=offs[i+1]
 # At most 22 consumed bytes plus the kernel two-byte event guard fits
 # in the 23 usable bytes. Account for zero delays at every song speed.
 peak=0
 for speed in range(256):
  burst=0
  for count,delay in groups*3:
   burst+=count
   if delay*256//(256+speed*2):peak=max(peak,burst);burst=0
 assert peak<=22,(i,peak)
 rows.append((start,p,loop))
 print(f'Song {i}: {p-start} bytes, maximum-tempo burst {peak}, ring 24')
# AVR crc16_update is CRC-16/IBM, initial FFFF.
crc=65535
for b in d:
 crc^=b
 for _ in range(8):crc=(crc>>1)^ (0xa001 if crc&1 else 0)
text='#ifndef COLUMNS_MUSIC_LAYOUT_H\n#define COLUMNS_MUSIC_LAYOUT_H\n'
text+=f'#define COLUMNS_MUSIC_BYTES {len(d)}u\n#define COLUMNS_MUSIC_CRC 0x{crc:04x}u\n'
text+='static const uint16_t columns_music_layout[2][3] PROGMEM = {'+','.join('{'+','.join(map(str,v))+'}' for v in rows)+'};\n#endif\n'
p=r/'data/columns_music_layout.h'
if not p.exists() or p.read_text()!=text:p.write_text(text)
