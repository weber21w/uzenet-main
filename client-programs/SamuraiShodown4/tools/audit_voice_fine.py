"""Refine candidate pitch/rate alignment; rankings do not assign game events."""
import hashlib,json,wave
from pathlib import Path
import numpy as np

R=Path(__file__).resolve().parents[1]; O=R/'build/voice-states'
scope={'__file__':str(R/'tools/audit_voice_samples.py')}
code=(R/'tools/audit_voice_samples.py').read_text().split('catalog=json.loads',1)[0]
exec(compile(code,'audit_voice_samples.py','exec'),scope)
readwav,resample,features=map(scope.get,('readwav','resample','features'))

def filtered(x):
    z=np.fft.rfft(x); hz=np.fft.rfftfreq(len(x),1/4000)
    z[(hz<100)|(hz>1500)]=0
    return np.fft.irfft(z,n=len(x))

def align(x,y):
    x=filtered(x); norm=np.linalg.norm(x); best=(0.,1.,0)
    def trial(scale):
        v=filtered(np.interp(np.arange(round(len(y)*scale))/scale,np.arange(len(y)),y))
        n=1<<(len(x)+len(v)-1).bit_length()
        c=np.fft.irfft(np.fft.rfft(x,n)*np.conj(np.fft.rfft(v,n)),n)
        lag=int(np.argmax(abs(c))); lag=lag if lag<=len(x)-1 else lag-n
        return float(abs(c).max()/(norm*np.linalg.norm(v)+1e-12)),float(scale),lag
    for scale in np.arange(.65,1.5501,.0025):
        result=trial(scale)
        if result[0]>best[0]:best=result
    center=best[1]
    for scale in np.arange(center-.0025,center+.00251,.000125):
        result=trial(scale)
        if result[0]>best[0]:best=result
    return best

def partial_align(x,y):
    """Match full SNES phrase to a longer take; retain >=85% time coverage.

    Normalize against all source energy, not just a tiny matching fragment.
    This is separate evidence, never a replacement for whole-clip rankings.
    """
    x=filtered(x); best=(0.,1.,0,0.)
    def trial(scale):
        v=filtered(np.interp(np.arange(round(len(y)*scale))/scale,np.arange(len(y)),y))
        n=1<<(len(x)+len(v)-1).bit_length()
        c=np.fft.irfft(np.fft.rfft(x,n)*np.conj(np.fft.rfft(v,n)),n)
        lags=np.arange(-len(v)+1,len(x))
        start=np.maximum(0,-lags); end=np.minimum(len(v),len(x)-lags)
        coverage=(end-start)/len(x); valid=coverage>=.85
        energy=np.r_[0,np.cumsum(v*v)]
        denom=np.linalg.norm(x)*np.sqrt(np.maximum(energy[end]-energy[start],1e-20))
        scores=abs(c[lags%n])/(denom+1e-12); scores[~valid]=0
        index=int(scores.argmax())
        return float(scores[index]),float(scale),int(lags[index]),float(coverage[index])
    for scale in np.arange(.8,1.2001,.0025):
        v=trial(scale)
        if v[0]>best[0]:best=v
    for scale in np.arange(best[1]-.0025,best[1]+.00251,.000125):
        v=trial(scale)
        if v[0]>best[0]:best=v
    return best

def main():
    rows=json.loads((O/'gen-remaining-rankings.json').read_text())+json.loads((O/'guy-dan-remaining-rankings.json').read_text())+json.loads((O/'followups-rankings.json').read_text())
    targets={'gen':(611141,612941),'dan':(589838,594905),'guy':(621446,618692,619601,622904)}
    reports=[]
    for who,offsets in targets.items():
        for offset in offsets:
            row=next(r for r in rows if r['fighter']==who and r['rom_offset']==offset and r['stage']=='combat')
            source=R/(row['snapshot']+'.wav'); x,rate=readwav(source); x=resample(x,rate)
            seen={}; candidates=[]
            for p in sorted((R/'assets/sfx'/who.capitalize()).glob('*.wav')):
                raw,sr=readwav(p); pcm=hashlib.sha256(raw.tobytes()).hexdigest()
                if pcm in seen:seen[pcm]['aliases'].append(p.name);continue
                y=resample(raw,sr); corr,scale,lag=align(x,y)
                partial,pscale,plag,coverage=partial_align(x,y)
                entry=dict(file=p.relative_to(R).as_posix(),aliases=[],correlation=round(corr,5),
                    scale=round(scale,6),lag_seconds=lag/4000,seconds=len(raw)/sr,
                    spectral_score=round(float(features(x)@features(y)),5),
                    partial_correlation=round(partial,5),partial_scale=round(pscale,6),
                    partial_lag_seconds=plag/4000,source_time_coverage=round(coverage,5),
                    source_sha256=hashlib.sha256(p.read_bytes()).hexdigest())
                seen[pcm]=entry;candidates.append(entry)
            candidates.sort(key=lambda c:c['correlation'],reverse=True)
            report=dict(fighter=who,rom_offset=offset,snapshot=row['snapshot'],pitch=row['pitch'],
                brr_sha256=row['brr_sha256'],source_seconds=len(x)/4000,candidates=candidates)
            reports.append(report);print(who,hex(offset),candidates[:3],flush=True)
    (O/'fine-voice-rankings.json').write_text(json.dumps(reports,indent=2)+'\n')

if __name__=='__main__':main()
