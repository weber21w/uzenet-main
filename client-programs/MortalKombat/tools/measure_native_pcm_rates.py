"""Fit raw source PCM to verified native audio, rather than infer pitch from MP3s."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=R/'build/native-audio-priority-baseline'
ref=json.loads((O/'native-audio-priority-reference.json').read_text())
assert ref['passed'] and ref['native_audio_byte_identical'] and ref['complete_state_equivalence_fields']==1100
audio=(D/'audio.pcm').read_bytes();assert hashlib.sha256(audio).hexdigest()==ref['audio_sha256']
meta=json.loads((D/'audio.json').read_text());rate=meta['sample_rate'];samples=np.frombuffer(audio,'<i2').reshape(-1,2).mean(1)
offsets=np.r_[0,np.cumsum([n for f,n in meta['frames']])]
rom=next((R/'assets').glob('*.md')).read_bytes();assert hashlib.sha256(rom).hexdigest()==EXPECTED
def bandpass(x):
    freq=np.fft.rfftfreq(len(x),1/rate);spectrum=np.fft.rfft(x)
    spectrum[(freq<400)|(freq>6000)]=0
    return np.fft.irfft(spectrum,n=len(x))
rows=[]
for case,ident,lo,hi in ((0,49,7000,9000),(1,24,10000,13000)):
    source=ref['cases'][case];start=source['audio_start_field']+14;end=start+60
    y=bandpass(samples[offsets[start]:offsets[end]])
    a,n,period=struct.unpack_from('>IHH',rom,0x281c50+ident*8);a&=0xffffff
    pcm=np.frombuffer(rom[a:a+n],np.int8).astype(float)
    sums=np.r_[0,np.cumsum(y)];squares=np.r_[0,np.cumsum(y*y)]
    def fit(native_rate):
        x=np.interp(np.arange(0,n,native_rate/rate),np.arange(n),pcm)
        x=bandpass(x);x-=x.mean();length=len(x)
        size=1<<(len(x)+len(y)-2).bit_length()
        dot=np.fft.irfft(np.fft.rfft(y,size)*np.fft.rfft(x[::-1],size),size)[length-1:len(y)]
        var=squares[length:]-squares[:-length]-(sums[length:]-sums[:-length])**2/length
        scores=abs(dot)/np.sqrt(np.maximum(1,var)*(x*x).sum());at=int(scores.argmax())
        return float(scores[at]),float(native_rate),at
    best=max(fit(f) for f in np.arange(lo,hi+1,25))
    best=max(fit(f) for f in np.arange(best[1]-25,best[1]+25.01,.5))
    assert best[0]>.5,(ident,'PCM correlation too weak to infer pitch',best)
    row=dict(case=source['name'],native_id=ident,source_period=period,source_bytes=n,
             measured_rate_hz=best[1],rate_search_step_hz=.5,normalized_correlation=best[0],
             audio_start_field=start,offset_samples=best[2],audio_rate_hz=rate,
             raw_pcm_sha256=hashlib.sha256(rom[a:a+n]).hexdigest())
    rows.append(row);print(row,flush=True)
report=dict(passed=True,source_sha256=EXPECTED,native_audio_sha256=ref['audio_sha256'],
            method=__doc__,bandpass_hz=[400,6000],cases=rows,
            scope='Empirical clip-specific rates. No universal period-to-rate formula asserted; not a runtime parity gate.')
(O/'native-pcm-rate-measurements.json').write_text(json.dumps(report,indent=2))
