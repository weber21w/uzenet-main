"""Refine source sample-rate matches for the uppercut reaction recordings."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'audio-cues-opt';out=O/'uppercut-sound-opt';out.mkdir(exist_ok=True)
raw=next((R/'assets').glob('*.md')).read_bytes();assert hashlib.sha256(raw).hexdigest()==EXPECTED
def match(x,y):
 n=len(x)
 if len(y)<n:y=np.pad(y,(0,n-len(y)))
 x=x-x.mean();z=1<<int(np.ceil(np.log2(n+len(y)-1)))
 dot=np.fft.irfft(np.fft.rfft(y,z)*np.conj(np.fft.rfft(x,z)),z)[:len(y)-n+1]
 sums=np.r_[0,np.cumsum(y)];sq=np.r_[0,np.cumsum(y*y)];v=(sq[n:]-sq[:-n])-(sums[n:]-sums[:-n])**2/n
 c=abs(dot)/np.sqrt(np.maximum(1,v)*(x*x).sum());i=int(c.argmax());return float(c[i]),i
results=[]
for ident,source in ((81,'sfx/male/mk1-00219.mp3'),(79,'sfx/sonya/mk1-00443.mp3'),(86,'sfx/liukang/mk1-00224.mp3')):
 a,n,period=struct.unpack_from('>IHH',raw,0x281c50+ident*8);a&=0xffffff;x=np.frombuffer(raw[a:a+n],np.int8).astype(float)
 active=np.flatnonzero(abs(x)>max(1,abs(x).max()*.06));left=max(0,int(active[0])-8);x=x[left:active[-1]+9]
 y=np.frombuffer((D/'decoded'/(Path(source).stem+'.pcm')).read_bytes(),'<i2').astype(float);best=(0,0,0)
 def trial(rate):
  xx=np.interp(np.arange(0,len(x),rate/16000),np.arange(len(x)),x);c,offset=match(xx,y);return c,offset,rate
 for rate in range(7400,8601,20):best=max(best,trial(rate))
 center=best[2]
 for rate in range(center-20,center+21):best=max(best,trial(rate))
 row=dict(native_id=ident,source=source,correlation=best[0],offset_samples=best[1],native_rate=best[2],native_period=period,native_bytes=n,native_address=a,trim_left_samples=left)
 results.append(row);print(row,flush=True)
(out/'matches.json').write_text(json.dumps(dict(source_sha256=EXPECTED,matches=results),indent=2))
