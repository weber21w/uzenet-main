"""Read a native room from either a plain pack or an exit-variant container."""
from pathlib import Path

def read_level_pack(path,phase=None,crc=None):
 data=Path(path).read_bytes()
 if data[:4]==b'GAU1':return data
 assert data[508:511]==b'GEX' and data[511], 'Invalid level container'
 count=data[511];size=(len(data)-512)//count
 assert size*count+512==len(data)
 if crc is not None:
  choice=next(i for i in range(count) if int.from_bytes(data[256+i*2:258+i*2],'little')==crc)
 else:choice=data[507] if phase is None else data[phase&255]
 assert choice<count
 pack=data[512+choice*size:512+(choice+1)*size]
 assert pack[:4]==b'GAU1'
 return pack
