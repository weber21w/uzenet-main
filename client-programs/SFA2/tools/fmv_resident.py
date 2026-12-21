"""Keep the movie's resident preload sectors equal to the final asset banks.

Every movie packet has twenty image/audio sectors and five preload sectors.
Run after all asset/directory patches, including the dialogue map, so normal
startup and skipped startup cannot install different gameplay tables.
"""
import hashlib,struct

def refresh(payload,meta):
 data=bytearray(payload);offset=meta['archive_fmv'];frames=meta['fmv_frames'];chunks=[];resident=0
 assert offset+frames*12800<=len(data)
 for source,destination,size in meta['boot_plan'][4:]:
  assert 0<=source<=source+size<=len(data) and 0<=destination<=destination+size<=0x400000
  for pos in range(0,size,506):
   part=bytes(data[source+pos:source+min(pos+506,size)]);chunks.append(struct.pack('<IH',destination+pos,len(part))+part.ljust(506,b'\0'))
  resident+=size
 assert len(chunks)<=frames*5
 changed=changed_bytes=0
 for i in range(frames*5):
  at=offset+i//5*12800+(20+i%5)*512;new=chunks[i]if i<len(chunks)else bytes(512);old=data[at:at+512]
  if old!=new:changed+=1;changed_bytes+=sum(a!=b for a,b in zip(old,new));data[at:at+512]=new
 return bytes(data),dict(passed=True,preload_chunks=len(chunks),resident_bytes=resident,changed_sectors=changed,changed_bytes=changed_bytes,payload_sha256=hashlib.sha256(data).hexdigest())
