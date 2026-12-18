"""Create a bounded probe plan. Flags: 1 controller,2 write pair,4 write stream,
8 receive,16 receive streams,32 final-CS,64 slow reference diagnostics.
Initial hardware pass uses flag 1."""
from pathlib import Path
import argparse,struct,zlib
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--flags',type=lambda v:int(v,0),default=1)
p.add_argument('--trials',type=int,default=1000000);p.add_argument('--streams',type=int,default=1000000)
p.add_argument('--low',type=int,default=12);p.add_argument('--high',type=int,default=24);a=p.parse_args()
assert 12<=a.low<=a.high<=24 and 1<=a.trials<=1000000 and 1<=a.streams<=1000000 and 0<=a.flags<=127
b=bytearray(512);b[:8]=b'UNSPIP01';b[8:11]=bytes([a.flags,a.low,a.high]);struct.pack_into('<II',b,12,a.trials,a.streams);struct.pack_into('<I',b,28,zlib.crc32(b[:28]));a.output.write_bytes(b)
