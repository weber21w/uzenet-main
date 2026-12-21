"""Inspect source noise and align the Amiga voice against the existing resource."""
from pathlib import Path
import subprocess,json
import numpy as np
from scipy.signal import correlate,welch
R=Path(__file__).resolve().parents[1];RATE=15180
ogg=R/'reference/audio/featured-sources/prepare.ogg'
voice=np.frombuffer(subprocess.check_output(['ffmpeg','-v','error','-i',str(ogg),'-f','f32le','-ac','1','-ar',str(RATE),'-']),dtype='<f4').astype(float)*128
voice.tofile(R/'build/featured-sfx-cleanup/prepare-amiga-float64.raw')
report={}
for name in ('bell','prepare'):
 x=np.frombuffer((R/f'resources/sfx/{name}.raw').read_bytes(),dtype=np.uint8).astype(float)-128
 frames=[x[i:i+256] for i in range(0,len(x)-255,128)]
 rms=np.array([np.sqrt(np.mean(f*f)) for f in frames]);quiet=np.argsort(rms)[:max(3,len(rms)//10)]
 f,p=welch(x,fs=RATE,nperseg=512)
 report[name]=dict(samples=len(x),rms=float(np.sqrt(np.mean(x*x))),rms_frame_quantiles=np.quantile(rms,[0,.1,.25,.5,.9,1]).tolist(),quiet_centres_ms=(quiet*128/RATE*1000).tolist(),high_band_fraction=float(p[f>4500].sum()/p.sum()))
 if name=='prepare':
  a=x-x.mean();b=voice-voice.mean();c=correlate(b,a,method='fft');at=np.argmax(np.abs(c));lag=at-(len(a)-1)
  lo=max(0,lag);end=min(len(b),lag+len(a));aa=a[lo-lag:end-lag];bb=b[lo:end]
  report['amiga_prepare']=dict(samples=len(voice),lag=int(lag),correlation=float(np.corrcoef(aa,bb)[0,1]),rms=float(np.sqrt(np.mean(voice*voice))))
(R/'build/featured-sfx-cleanup/source-analysis.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
