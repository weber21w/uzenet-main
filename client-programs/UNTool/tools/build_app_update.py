"""Package an application update for one exact existing ESP8266 layout."""
import argparse, struct, zlib
from pathlib import Path

TABLE_CRC={1:0xfea886de,2:0xb51f1f9e}
def build(app,table,profile,build_id):
    if profile not in TABLE_CRC or len(table)!=3072 or zlib.crc32(table)!=TABLE_CRC[profile]:
        raise ValueError('unsupported partition table')
    limit=0xd0000 if profile==1 else 0xe0000
    if not app or len(app)>limit or app[0]!=0xe9 or not 0<build_id<0xffffffff:
        raise ValueError('invalid/oversized application')
    h=bytearray(b'\xff'*512);h[:8]=b'UZAPP001'
    struct.pack_into('<IIIII',h,8,profile,512,len(app),zlib.crc32(app),TABLE_CRC[profile])
    struct.pack_into('<II',h,28,build_id,0)
    struct.pack_into('<I',h,32,zlib.crc32(h[:32]))
    return bytes(h)+app
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--app',type=Path,required=True);p.add_argument('--table',type=Path,required=True)
    p.add_argument('--profile',type=int,choices=(1,2),required=True);p.add_argument('--output',type=Path,required=True)
    p.add_argument('--build-id',type=lambda x:int(x,0),required=True)
    a=p.parse_args();data=build(a.app.read_bytes(),a.table.read_bytes(),a.profile,a.build_id)
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data)
    print('Built',a.output,len(data),'bytes; application only')
