#!/usr/bin/env python3
"""Review a source-driven three-tone ready cue within the existing music slot."""
import copy
import json
from pathlib import Path

import numpy as np

from build_music import encode_events, note, pc, build_pregame
from midi_audio_review import Synth, stage
from review_midi_sfx_fit import ROOT, FRAME, RATE, reference, mixer_samples, metrics, write_wav
from finish_midi_audio import listening


def main():
    out=ROOT/'build/midi-audio-complete';out.mkdir(exist_ok=True)
    fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
    patches={int(k):(v[0],[tuple(e)for e in v[1]]+[(v[2],'PC_NOTE_CUT',0)],v[2])for k,v in fit['patches'].items()}
    source=reference('ready');end=270;nfft=2048;window=np.hanning(nfft)
    families=[27,28,30]
    notes=np.arange(36,100)
    models=[];identities=[]
    for p in families:
        page=fit['waves'][fit['patch_waves'][str(p)]]
        for key in notes:
            audio=mixer_samples(page,fit['steps'][key],111,4096)[0].astype(float)-128
            block=np.array([audio[start:start+nfft]*window for start in (0,512,1024,1536)])
            power=np.mean(abs(np.fft.rfft(block,axis=1))**2,axis=0)
            power=np.convolve(power,[.2,.6,.2],mode='same')
            models.append(power);identities.append((p,int(key)))
    models=np.array(models);normal=np.sqrt((models*models).sum(axis=1));unit=models/normal[:,None]
    padded=np.pad(source,(nfft//2,max(nfft,end*FRAME+nfft-len(source))));groups=[]
    for t in range(0,end,3):
        block=padded[t*FRAME:t*FRAME+nfft]*window
        power=np.convolve(abs(np.fft.rfft(block))**2,[.2,.6,.2],mode='same')
        residual=power.copy();chosen=[]
        for role in range(3):
            scores=unit@residual
            for i,(p,key)in enumerate(identities):
                if role==1 and not(36<=key<=64):scores[i]=-1
                if role!=1 and key<52:scores[i]=-1
                if any(abs(key-k)<2 for _,k,_ in chosen):scores[i]=-1
            index=int(scores.argmax());p,key=identities[index]
            coefficient=max(0,float(models[index]@residual/(models[index]@models[index]+1e-12)))
            explained=coefficient*models[index]
            strength=float(np.sqrt(max(explained.sum(),0)))
            chosen.append((p,key,strength))
            residual=np.maximum(0,residual-explained)
        groups.append(chosen)
    peak=max(strength for group in groups for _,_,strength in group)
    events=[(0,pc(ch,families[ch]))for ch in range(3)]
    old=[None]*3;last_change=[-100]*3
    for index,group in enumerate(groups):
        frame=index*3
        for ch,(p,key,strength)in enumerate(group):
            velocity=int(np.clip(round(strength/max(peak,1e-12)*100/8)*8,0,104))
            if velocity<16:
                new=None
            else:new=(p,key,velocity)
            if new==old[ch]:continue
            if new and old[ch] and new[:2]==old[ch][:2] and (abs(new[2]-old[ch][2])<16 or frame-last_change[ch]<6):continue
            if new:
                if not old[ch] or p!=old[ch][0]:events.append((frame,pc(ch,p)))
                events.append((frame,note(ch,key,velocity)))
            elif old[ch]:events.append((frame,note(ch,old[ch][1],0)))
            old[ch]=new;last_change[ch]=frame
    for ch in range(3):events.append((end-1,note(ch,60,0)))
    candidate=encode_events(events,end,False)
    # Compare against the existing encoded ready cue, not a transcription.
    baseline=build_pregame()
    def synth(raw):return stage(Synth(fit['waves'],fit['steps'],patches,fit['patch_waves']),4.5,raw)
    before=synth(baseline);after=synth(candidate)
    a,b=metrics(source,before,end),metrics(source,after,end)
    accepted=all(b[k]<a[k]*.9 for k in ('spectral_distance_512','spectral_distance_2048')) and len(candidate)<=1200
    (out/'ready-candidate.DAT').write_bytes(candidate)
    listening(out/'ready-listening.wav',[source,before,after])
    report={'accepted':accepted,'bytes_before':len(baseline),'bytes_candidate':len(candidate),'before':a,'candidate':b,'source':'ready.flac','duration_frames':end}
    (out/'ready-report.json').write_text(json.dumps(report,indent=2)+'\n')
    if accepted:
        (ROOT/'data/music/sequences/PREGAME.DAT').write_bytes(candidate)
    print(json.dumps(report),flush=True)


if __name__=='__main__':main()
