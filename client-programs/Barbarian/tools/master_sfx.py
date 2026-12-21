"""Offline gentle noise reduction and bounded leveling, before ADPCM search.

Original unsigned 8-bit PCM resources remain immutable. All processing uses
floating point until the final PCM8 target is written; clip lengths stay fixed.
"""
from pathlib import Path
import hashlib,json
import numpy as np
from scipy.signal import butter,sosfiltfilt,stft,istft
from scipy.ndimage import uniform_filter
R=Path(__file__).resolve().parents[1];RATE=15180
TARGET_DBFS=-18.;MAX_GAIN_DB=12.;PEAK=96.;MIN_MASK=10**(-9/20)
LEVEL_OVERRIDES={'bell':(-13.,24.),'prepare':(-13.,24.)}

def denoise(x):
    x=np.asarray(x,dtype=float)
    if len(x)<32:return x.copy()
    # Remove DC/rumble before estimating broadband noise, especially guard's
    # large DC bias. Short sounds lack enough frames for a reliable profile.
    y=sosfiltfilt(butter(2,65,fs=RATE,btype='highpass',output='sos'),x)
    if len(x)<1024:return y
    _,t,z=stft(y,fs=RATE,nperseg=512,noverlap=384,boundary='zeros')
    power=np.abs(z)**2
    interior=(t>=256/RATE)&(t<=(len(y)-256)/RATE)
    noise=np.quantile(power[:,interior],.15,axis=1)
    # A broadband cap prevents a persistent tone being mistaken for hiss.
    ceiling=np.median(noise[17:])*3
    noise=np.minimum(noise,ceiling)
    mask=np.sqrt(np.maximum(0,1-1.5*noise[:,None]/np.maximum(power,1e-15)))
    mask=uniform_filter(np.clip(mask,MIN_MASK,1),size=(3,3),mode='nearest')
    _,out=istft(z*mask,fs=RATE,nperseg=512,noverlap=384,boundary=True)
    return out[:len(x)]

def level(x,target_dbfs=TARGET_DBFS,max_gain_db=MAX_GAIN_DB):
    target=128*10**(target_dbfs/20)
    def render(gain):return PEAK*np.tanh(x*gain/PEAK)
    lo,hi=1.,10**(max_gain_db/20)
    for _ in range(36):
        mid=(lo+hi)/2
        if np.sqrt(np.mean(render(mid)**2))<target:lo=mid
        else:hi=mid
    gain=(lo+hi)/2;y=render(gain)
    # Silence the exact endpoints without changing duration; avoid clicks from
    # old cut points, high-pass settling or ADPCM initialization.
    fade=min(round(RATE*.002),len(y)//4)
    if fade:y[:fade]*=np.linspace(0,1,fade);y[-fade:]*=np.linspace(1,0,fade)
    return y,20*np.log10(gain)

def stats(x):
    x=np.asarray(x,dtype=float)
    return dict(mean=float(x.mean()),rms_dbfs=float(20*np.log10(max(np.sqrt(np.mean(x*x))/128,1e-12))),
                peak=float(np.max(np.abs(x))),rail_samples=int(np.sum(np.abs(x)>=127)))

def main():
    original=json.loads((R/'reference/audio/original-manifest.json').read_text())
    out=R/'data/sfx-mastered';out.mkdir(exist_ok=True);clips=[]
    for row in original['clips']:
        raw=(R/row['file']).read_bytes();assert hashlib.sha256(raw).hexdigest()==row['sha256']
        x=np.frombuffer(raw,dtype=np.uint8).astype(float)-128
        target_dbfs,max_gain_db=LEVEL_OVERRIDES.get(row['name'],(TARGET_DBFS,MAX_GAIN_DB))
        cleaned=denoise(x);leveled,gain=level(cleaned,target_dbfs,max_gain_db)
        target=np.clip(np.rint(leveled+128),0,255).astype(np.uint8).tobytes()
        path=out/(row['name']+'.raw');path.write_bytes(target)
        assert len(target)==len(raw)
        clips.append(dict(name=row['name'],file=path.relative_to(R).as_posix(),samples=len(raw),
            sha256=hashlib.sha256(target).hexdigest(),original_sha256=row['sha256'],
            before=stats(x),cleaned=stats(cleaned),target=stats(np.frombuffer(target,dtype=np.uint8).astype(float)-128),
            applied_gain_db=float(gain),spectral_denoise=len(x)>=1024,
            target_rms_dbfs=target_dbfs,max_gain_db=max_gain_db))
    report=dict(rate=RATE,clips=clips,target_rms_dbfs=TARGET_DBFS,max_gain_db=MAX_GAIN_DB,
        soft_peak=PEAK,highpass_hz=65,maximum_spectral_reduction_db=9,
        endpoints_faded_ms=2,original_sources_unchanged=True,lengths_unchanged=True,
        noise_profile='per-bin 15th percentile, capped at 3x broadband median; no clean recording available',
        validated_listening_preference=False,clip_level_overrides={name:dict(target_dbfs=p[0],max_gain_db=p[1]) for name,p in LEVEL_OVERRIDES.items()})
    (out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Prepared',len(clips),'cleaned/leveled targets; original sources untouched')
    for row in clips:print(row['name'],round(row['before']['rms_dbfs'],1),'->',round(row['target']['rms_dbfs'],1),'dBFS')
if __name__=='__main__':main()
