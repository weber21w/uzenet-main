"""Export original announcer calls from isolated executed SNES voice 7.
The three numeral BRR blocks are independently matched back to ROM bytes.
"""
import hashlib,json,wave
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[1]

def generate():
 out=ROOT/'assets/sfx/Announcer';out.mkdir(exist_ok=True)
 rows=[]
 windows=[('round-1','announcer-isolated',1906,2029),('round-2','announcer-isolated',3290,3414),('round-3','announcer-three',4738,4860),('fight','announcer-isolated',2030,2280),('ko','announcer-isolated',2524,2670)]
 for name,folder,lo,hi in windows:
  base=ROOT/'build'/folder;log=np.loadtxt(base/'dsp.csv',delimiter=',',dtype=np.int64)
  # Each recorded row stores the byte offset after that video field.
  first=int(log[log[:,0]==lo-1,1][0]);last=int(log[log[:,0]==hi,1][0])
  raw=(base/'audio.s16le').read_bytes()[first:last];stereo=np.frombuffer(raw,dtype='<i2').reshape(-1,2).astype(np.int32)
  pcm=np.round(stereo.mean(axis=1)).astype(np.int16)
  audible=np.flatnonzero(abs(pcm.astype(np.int32))>160);assert len(audible)>1000,name
  start=max(0,int(audible[0])-160);end=min(len(pcm),int(audible[-1])+321);pcm=pcm[start:end]
  # Audio from this libretro core is 32040 stereo frames/second.
  with wave.open(str(out/(name+'.wav')),'wb') as f:f.setnchannels(1);f.setsampwidth(2);f.setframerate(32040);f.writeframes(pcm.astype('<i2').tobytes())
  rows.append(dict(name=name,source=str(base.relative_to(ROOT)),channel=7,fields=[lo,hi],source_byte_range=[first,last],trim_samples=[start,end],rate=32040,seconds=len(pcm)/32040,sha256=hashlib.sha256((out/(name+'.wav')).read_bytes()).hexdigest()))
 rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes();samples=[]
 for folder,t,src,label in [('announcer-isolated',1912,19,'round'),('announcer-isolated',1992,20,'one'),('announcer-isolated',3372,20,'two'),('announcer-three',4820,20,'three'),('announcer-isolated',2032,21,'fight'),('announcer-isolated',2532,19,'ko')]:
  snap=(ROOT/f'build/{folder}/{t:06}.spc').read_bytes();ram=snap[256:65792];reg=snap[65792:65920];a=int.from_bytes(ram[reg[93]*256+src*4:reg[93]*256+src*4+2],'little');b=bytearray()
  for n in range(6000):
   block=ram[a:a+9];assert len(block)==9;b.extend(block);a+=9
   if block[0]&1:break
  offset=rom.find(b);assert offset>=0,label
  samples.append(dict(label=label,rom_offset=offset,bytes=len(b),sha256=hashlib.sha256(b).hexdigest()))
 result=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),clips=rows,original_brr_samples=samples)
 (out/'sources.json').write_text(json.dumps(result,indent=2));print(json.dumps(rows,indent=2))
 return result
if __name__=='__main__':generate()
