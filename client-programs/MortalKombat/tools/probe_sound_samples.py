"""Identify supplied clips against signed PCM in the enhanced native ROM.

Host analysis only. Results are waveform correlations, not an arcade provenance
claim. No extracted source sample is installed into the game by this tool.
"""
import concurrent.futures,hashlib,json,subprocess,struct
from pathlib import Path
import numpy as np
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];D=R/'build/actors/audio-cues-opt';D.mkdir(exist_ok=True)
rom=next((R/'assets').glob('*.md')).read_bytes();assert hashlib.sha256(rom).hexdigest()==EXPECTED
files=sorted((R/'assets/sfx').rglob('*.mp3'))+sorted((R/'assets/sfx').rglob('*.wav'))
cache=D/'decoded';cache.mkdir(exist_ok=True)
def decode(p):
 out=cache/(p.stem+'.pcm')
 if not out.exists():out.write_bytes(subprocess.run(['ffmpeg','-v','error','-i',str(p),'-ac','1','-ar','16000','-f','s16le','-'],stdout=subprocess.PIPE,check=True).stdout)
 x=np.frombuffer(out.read_bytes(),'<i2').astype(float);return p.relative_to(R/'assets').as_posix(),x
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:clips=list(pool.map(decode,files))
# Signed waveform descriptors at a common normalized duration. Absolute onset
# is removed using a small threshold before candidate rate/offset refinement.
def trim(x):
 ix=np.flatnonzero(np.abs(x)>max(1,np.max(np.abs(x))*.08))
 return x[max(0,ix[0]-8):min(len(x),ix[-1]+9)] if len(ix) else x
def signature(x):
 x=trim(x);n=256;frame=max(1,len(x)//n)
 x=x[:len(x)//frame*frame].reshape(-1,frame)
 e=np.sqrt(np.mean(x*x,axis=1));e=np.interp(np.linspace(0,len(e)-1,n),np.arange(len(e)),e);e-=e.mean()
 return e/(np.linalg.norm(e)+1e-12)
features=np.stack([signature(x) for _,x in clips]);records=[]
for ident in range(112):
 raw,n,rate=struct.unpack_from('>IHH',rom,0x281c50+ident*8);a=raw&0xffffff
 if not n or a+n>len(rom) or a<0x1e0000:continue
 pcm=np.frombuffer(rom[a:a+n],np.int8).astype(float)
 scores=features@signature(pcm);ix=np.argsort(scores)[-6:][::-1]
 record=dict(native_id=ident,address=a,bytes=n,period=rate,candidates=[dict(source=clips[i][0],envelope_correlation=float(scores[i]),samples=len(clips[i][1])) for i in ix])
 records.append(record)
(D/'native-sound-candidates.json').write_text(json.dumps(dict(source_sha256=EXPECTED,records=records),indent=2))
for r in records:print(r['native_id'],r['bytes'],r['period'],[(c['source'],round(c['envelope_correlation'],3)) for c in r['candidates'][:3]],flush=True)
