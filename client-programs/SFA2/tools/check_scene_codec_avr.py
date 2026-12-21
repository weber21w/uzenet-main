"""Execute the linked lossless loader with hostile ABI-clobbering I/O.

Check every token, input/output boundaries, bank crossings, short reads and
failures against the independent byte-format decoder; no runtime C is used.
"""
import argparse,hashlib,json,random,struct
from pathlib import Path
from runtime_avr_model import RuntimeAVR
from scene_codec import encode,decode
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
class Decoder(RuntimeAVR):
 def service(self,name):
  if name=='pf_lseek':
   self.pos=self.u32(22)-61952-self.source;self.calls_io.append(('seek',self.u32(22)))
   if not self.seek_error:self.val('walk_cache',self.u32(22),4,22)
   return self.return_service(self.seek_error,16)
  if name=='pf_read':
   n=self.word(22);dest=self.word(24);got=self.word(20);self.read_count+=1
   if self.read_count==self.read_error:return self.return_service(1,16)
   raw=self.disk[self.pos:self.pos+min(n,self.read_size)];self.pos+=len(raw);self.val('walk_cache',self.source+61952+self.pos,4,22)
   self.mem[dest:dest+len(raw)]=raw;self.mem[got:got+2]=len(raw).to_bytes(2,'little')
   self.calls_io.append(('read',n,len(raw)))
   return self.return_service(0,16)
  if name=='SpiRamWriteFrom':
   address=(self.r[24]<<16)|self.word(22);n=self.word(18);src=self.word(20)
   assert address==self.destination+len(self.output) and 0<n<=64
   self.output.extend(self.mem[src:src+n]);return self.return_service()
  raise ValueError(name)
c=Decoder(O);rng=random.Random(1817);cases=0
def run(packed,size,expected=None,read_size=64,read_error=-1,seek_error=0,dry=False,destination=0x1fff1):
 global cases
 c.fresh();c.hooks={c.sym[n]:n for n in('pf_lseek','pf_read','SpiRamWriteFrom')}
 c.source=123;c.destination=destination;c.disk=packed;c.pos=0;c.read_count=0;c.calls_io=[];c.output=bytearray();c.read_size=read_size;c.read_error=read_error;c.seek_error=seek_error
 c.put('walk_cache',bytes((i*71+3)&255 for i in range(256)));before=c.get('walk_cache',256)
 c.val('load_step',97,2);c.val('load_fraction',13,2);c.val('load_pixel',5);c.val('walk_load_bytes',17,4);c.val('walk_error',254 if dry else 255)
 c.r[22:26]=list(c.source.to_bytes(4,'little'));c.r[18:22]=list(destination.to_bytes(4,'little'));c.r[14:18]=list(size.to_bytes(4,'little'));saved=c.r[:]
 c.run(c.sym['CopySceneRLE'],-1);c.abi(saved)
 assert c.get('walk_cache',22)==before[:22] and c.get('walk_cache',16,26)==before[26:42] and c.get('walk_cache',86,170)==before[170:]
 assert c.num('walk_load_bytes',4)==size+17 and len(c.output)<=size
 if dry:assert c.r[24]==0 and not c.calls_io and not c.output
 elif expected is not None:assert c.r[24]==0 and c.output==expected,(cases,c.r[24],len(c.output),len(expected))
 else:assert c.r[24]==(6 if seek_error else 5),(cases,c.r[24])
 cases+=1
for control in range(256):
 raw=bytes([control])*((control&127)+3)if control&128 else rng.randbytes(control+1)
 packed=bytes([control,control])if control&128 else bytes([control])+raw
 run(packed,len(raw),raw)
for n in(0,1,2,3,63,64,65,127,128,129,130,131,255,256,257,511,512,513,1024,4096):
 raw=(rng.randbytes(31)+bytes([17])*193)*((n+223)//224);raw=raw[:n];packed=encode(raw)
 assert decode(packed,n)==(raw,len(packed))
 for chunk in(1,7,63,64,511,512):run(packed,n,raw,read_size=chunk)
 run(packed,n,dry=True);run(packed,n,seek_error=1)
for n in(1,2,5,16):
 raw=rng.randbytes(1024);run(encode(raw),len(raw),read_error=n)
run(b'',1);run(b'\x00',1);run(b'\x80',3);run(b'\xff\x11',129)
report=dict(passed=True,cases=cases,all_256_controls=True,short_reads=True,error_paths=True,bank_crossings=True,
 FATFS_and_selected_records_preserved=True,existing_scratch_only=True,callee_ABI=True,
 code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'scene-codec-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
