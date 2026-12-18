"""Refine envelope candidates with normalized full-waveform correlation."""
import argparse,json,struct
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];D=R/'build/actors/audio-cues-opt'
p=argparse.ArgumentParser();p.add_argument('ids',nargs='+',type=int);p.add_argument('--all-clips',action='store_true');args=p.parse_args()
rom=next((R/'assets').glob('*.md')).read_bytes();candidates=json.loads((D/'native-sound-candidates.json').read_text())
def trim(x):
 ix=np.flatnonzero(np.abs(x)>max(1,abs(x).max()*.06));return x[max(0,ix[0]-8):min(len(x),ix[-1]+9)] if len(ix) else x
def correlate(x,y):
 x=x-x.mean();y=y-y.mean();n=1<<int(np.ceil(np.log2(len(x)+len(y)-1)))
 c=np.fft.irfft(np.fft.rfft(y,n)*np.conj(np.fft.rfft(x,n)),n)
 return float(abs(c).max()/max(1e-12,np.sqrt((x*x).sum()*(y*y).sum())))
results=[]
for ident in args.ids:
 a,n,rate=struct.unpack_from('>IHH',rom,0x281c50+ident*8);a&=0xffffff;x=trim(np.frombuffer(rom[a:a+n],np.int8).astype(float))
 row=next(r for r in candidates['records'] if r['native_id']==ident)
 sources=[p.relative_to(R/'assets').as_posix() for p in sorted((R/'assets/sfx').rglob('*')) if p.suffix in ('.mp3','.wav')] if args.all_clips else [c['source'] for c in row['candidates']]
 scores=[]
 for source in sources:
  y=trim(np.frombuffer((D/'decoded'/(Path(source).stem+'.pcm')).read_bytes(),'<i2').astype(float));best=(0,1)
  for scale in np.linspace(.90,1.10,41):
   xx=np.interp(np.linspace(0,len(x)-1,int(len(y)*scale)),np.arange(len(x)),x);value=correlate(xx,y)
   if value>best[0]:best=(value,float(scale))
  scores.append(dict(source=source,correlation=best[0],scale=best[1]))
 scores.sort(key=lambda v:-v['correlation'])
 for c in scores[:6]:
  y=trim(np.frombuffer((D/'decoded'/(Path(c['source']).stem+'.pcm')).read_bytes(),'<i2').astype(float));center=c['scale']
  for scale in np.linspace(center-.006,center+.006,61):
   xx=np.interp(np.linspace(0,len(x)-1,int(len(y)*scale)),np.arange(len(x)),x);value=correlate(xx,y)
   if value>c['correlation']:c.update(correlation=value,scale=float(scale))
 scores.sort(key=lambda v:-v['correlation']);result=dict(native_id=ident,candidates=scores[:6]);results.append(result)
 print(ident,[(c['source'],round(c['correlation'],4),round(c['scale'],4)) for c in scores[:3]],flush=True)
(D/('waveform-'+','.join(map(str,args.ids))+'.json')).write_text(json.dumps(results,indent=2))
