from pathlib import Path
import struct
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet');d=(r/'data/columns_music.bin').read_bytes();offs=struct.unpack_from('<3I',d)
for i in range(2):
 p=offs[i];start=p;loop=p;groups=[];n=0
 while True:
  c=d[p];p+=1;n+=1
  if c<0xa0 or c&0xe0 in (0xa0,0xe0):p+=1;n+=1
  elif c&3==1:loop=p
  elif c&3==0:groups.append((n,0));break
  elif c&3==2:groups.append((n,0));break
  else:
   delay=((c&28)>>2)+1
   if delay==8:delay=d[p];p+=1;n+=1
   groups.append((n,delay));n=0
 maxburst=0;burst=0
 for count,delay in groups*2:
  burst+=count
  if delay*256//766: maxburst=max(maxburst,burst);burst=0
 print(i, 'offset',start,'end',p,'loop',loop,'peak maximum-tempo burst',maxburst)
