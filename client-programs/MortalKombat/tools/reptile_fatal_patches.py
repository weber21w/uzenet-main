"""Byte-run costume overlays sharing the original paired fatality frames."""
import struct
from pathlib import Path

def append(root,archive):
 jobs=[]
 for style,source in enumerate((2,6)):
  for victim in range(8):jobs.append((f'reptile-{style}-{victim}',f'{source}-{victim if victim<7 else 6}',False))
 for winner in range(7):jobs.append((f'victim-reptile-{winner}',f'{winner}-6',False))
 jobs.append(('pit-reptile','pit-6',True))
 offsets=[];reports=[]
 for name,base,pit in jobs:
  src=(root/f'build/fatal-pair-{base}/clip.bin').read_bytes();dst=(root/f'build/fatal-pair-{name}/clip.bin').read_bytes()
  blob=bytearray(1200);known={};maximum=0
  for frame in range(100):
   a,*shape=struct.unpack_from('<IBBBB',src,frame*8);b,*other=struct.unpack_from('<IBBBB',dst,frame*8)
   assert shape==other,(name,frame,shape,other)
   size=shape[2]*shape[3]//2
   for flip in range(2):
    old=src[a+(size*flip if not pit else 0):a+(size*flip if not pit else 0)+size]
    new=dst[b+(size*flip if not pit else 0):b+(size*flip if not pit else 0)+size]
    runs=bytearray();pos=0
    while pos<size:
     if old[pos]==new[pos]:pos+=1;continue
     end=pos+1
     while end<size and end-pos<128 and (old[end]!=new[end] or any(old[k]!=new[k] for k in range(end,min(end+4,size)))):end+=1
     runs.extend(struct.pack('<HB',pos,end-pos));runs.extend(new[pos:end]);pos=end
    key=bytes(runs)
    if key not in known:known[key]=len(blob);blob.extend(runs)
    struct.pack_into('<IH',blob,frame*12+flip*6,known[key],len(runs));maximum=max(maximum,len(runs))
  assert maximum<=8192,(name,maximum)
  offsets.append(len(archive));archive.extend(blob)
  reports.append(dict(name=name,base=base,offset=offsets[-1],bytes=len(blob),max_frame_bytes=maximum,full_variant_bytes=len(dst)))
 return offsets,reports
