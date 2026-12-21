"""Check ambiguous voice copies against a short FIR with held-out audio blocks.

Unknown low-pass phase can reduce waveform correlation. A 17-tap linear
filter is fitted only on alternating 40 ms blocks and evaluated on the other
blocks. This is supplementary evidence; it never assigns runtime events.
"""
import hashlib,json
from pathlib import Path
import numpy as np
from audit_voice_fine import filtered,readwav,resample

R=Path(__file__).resolve().parents[1];O=R/'build/voice-states'

def evaluate(x,y,scale,lag):
    v=filtered(np.interp(np.arange(round(len(y)*scale))/scale,np.arange(len(y)),y))
    t=np.arange(len(x))-lag
    overlap=(t>=0)&(t<len(v))
    if overlap.mean()<.70:return -1.,0.
    # Keep the entire reference, including uncovered samples, in validation.
    base=np.interp(t,np.arange(len(v)),v,left=0,right=0)
    design=np.lib.stride_tricks.sliding_window_view(np.pad(base,8),17).copy()
    pred=np.zeros(len(x));fold=(np.arange(len(x))//160)%2
    for f in (0,1):
        train=fold!=f;test=fold==f
        a=design[train];target=x[train]
        covariance=a.T@a; ridge=np.trace(covariance)*.001/17+1e-12
        weights=np.linalg.solve(covariance+np.eye(17)*ridge,a.T@target)
        pred[test]=design[test]@weights
    variance=np.sum((x-x.mean())**2)
    r2=1-np.sum((pred-x)**2)/(variance+1e-12)
    corr=float(np.dot(pred,x)/(np.linalg.norm(pred)*np.linalg.norm(x)+1e-12))
    return float(r2),corr

def main():
    reports=[]
    for row in json.loads((O/'fine-voice-rankings.json').read_text()):
        x,rate=readwav(R/(row['snapshot']+'.wav'));x=filtered(resample(x,rate))
        ranks=[]
        for c in row['candidates']:
            raw,rate=readwav(R/c['file']);y=resample(raw,rate)
            best=(-1.,0.,c['scale'],round(c['lag_seconds']*4000))
            for scale in np.arange(c['scale']-.003,c['scale']+.00301,.0005):
                for lag in (round(c['lag_seconds']*4000),round(c.get('partial_lag_seconds',0)*4000)):
                    score,corr=evaluate(x,y,scale,lag)
                    if score>best[0]:best=(score,corr,float(scale),lag)
            ranks.append(dict(file=c['file'],heldout_r2=round(best[0],5),
                heldout_correlation=round(best[1],5),scale=round(best[2],6),lag_seconds=best[3]/4000,
                source_sha256=c['source_sha256']))
        ranks.sort(key=lambda c:c['heldout_r2'],reverse=True)
        report=dict(fighter=row['fighter'],rom_offset=row['rom_offset'],snapshot=row['snapshot'],candidates=ranks)
        reports.append(report);print(row['fighter'],hex(row['rom_offset']),ranks[:3],flush=True)
    (O/'filter-fit-rankings.json').write_text(json.dumps(dict(method=__doc__,
        script_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        input_sha256=hashlib.sha256((O/'fine-voice-rankings.json').read_bytes()).hexdigest(),cases=reports),indent=2)+'\n')

if __name__=='__main__':main()
