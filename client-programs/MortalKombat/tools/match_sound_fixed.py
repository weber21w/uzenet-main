"""Match native signed PCM, including truncated clips, at source sample rates."""
import argparse,json,struct
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];D=R/'build/actors/audio-cues-opt';rom=next((R/'assets').glob('*.md')).read_bytes()
p=argparse.ArgumentParser();p.add_argument('ids',nargs='+',type=int);args=p.parse_args()
clips=[(f.relative_to(R/'assets').as_posix(),np.frombuffer((D/'decoded'/(f.stem+'.pcm')).read_bytes(),'<i2').astype(float)) for f in sorted((R/'assets/sfx').rglob('*')) if f.suffix in ('.mp3','.wav')]
def match(x,y):
 n=len(x)
 if len(y)<n:y=np.pad(y,(0,n-len(y)))
 x=x-x.mean();z=1<<int(np.ceil(np.log2(n+len(y)-1)))
 dot=np.fft.irfft(np.fft.rfft(y,z)*np.conj(np.fft.rfft(x,z)),z)[:len(y)-n+1]
 sums=np.r_[0,np.cumsum(y)];sq=np.r_[0,np.cumsum(y*y)];v=(sq[n:]-sq[:-n])-(sums[n:]-sums[:-n])**2/n
 c=abs(dot)/np.sqrt(np.maximum(1,v)*(x*x).sum());i=int(c.argmax());return float(c[i]),i
results=[]
for ident in args.ids:
 a,n,p=struct.unpack_from('>IHH',rom,0x281c50+ident*8);a&=0xffffff;x=np.frombuffer(rom[a:a+n],np.int8).astype(float)
 active=np.flatnonzero(abs(x)>max(1,abs(x).max()*.06));x=x[max(0,active[0]-8):active[-1]+9]
 scores=[]
 for source,y in clips:
  best=(0,0,0)
  for rate in (8000,12000):
   xx=np.interp(np.arange(0,len(x),rate/16000),np.arange(len(x)),x);c,offset=match(xx,y)
   if c>best[0]:best=(c,offset,rate)
  scores.append(dict(source=source,correlation=best[0],offset_samples=best[1],native_rate=best[2]))
 scores.sort(key=lambda c:-c['correlation']);results.append(dict(native_id=ident,candidates=scores[:6]))
 print(ident,[(c['source'],round(c['correlation'],4),c['native_rate']) for c in scores[:3]],flush=True)
(D/('fixed-'+','.join(map(str,args.ids))+'.json')).write_text(json.dumps(results,indent=2))
