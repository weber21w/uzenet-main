"""Lossless rectangular crops with shared identical payloads for native poses."""
import struct
COUNT=976
STRIDE=312
INDEX_BYTES=COUNT*8
def pack_poses(raw):
 assert len(raw)==COUNT*STRIDE
 result=bytearray(INDEX_BYTES);unique={}
 for frame in range(COUNT):
  pose=raw[frame*STRIDE:(frame+1)*STRIDE];assert all(pose[y*13+12]==0 for y in range(24))
  points=[(x,y) for y in range(24) for x in range(12) if pose[y*13+x]]
  if points:
   x0=min(x for x,y in points)//2*2;x1=(max(x for x,y in points)+2)//2*2
   y0=min(y for x,y in points)//2*2;y1=(max(y for x,y in points)+2)//2*2
  else:x0=x1=y0=y1=0
  crop=b''.join(pose[y*13+x0:y*13+x1] for y in range(y0,y1))
  key=(x1-x0,y1-y0,crop)
  if key not in unique:unique[key]=len(result);result.extend(crop)
  struct.pack_into('<IBBBB',result,frame*8,unique[key],x0,y0,x1-x0,y1-y0)
 # Every input byte must round-trip, including transparent padding.
 for frame in range(COUNT):
  offset,x,y,w,h=struct.unpack_from('<IBBBB',result,frame*8);decoded=bytearray(STRIDE)
  for row in range(h):decoded[(y+row)*13+x:(y+row)*13+x+w]=result[offset+row*w:offset+(row+1)*w]
  assert decoded==raw[frame*STRIDE:(frame+1)*STRIDE],frame
 return bytes(result)
