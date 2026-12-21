"""Joust-style fixed-reference filter search for Barbarian's actual ADPCM2.

Offline only: immutable PCM originals, fixed sample rate, clip sizes and mixer.
Optional mastered targets change source gain/tonality before codec grading.
The score is an engineering proxy, not a validated listening preference.
"""
from pathlib import Path
import argparse,hashlib,json,re,wave,shutil
import numpy as np
import scipy
from scipy.signal import butter,sosfiltfilt,stft
from adpcm_codec import encode_precedent,decode_precedent
R=Path(__file__).resolve().parents[1];RATE=15180

def spectrum(pcm):
    x=(np.frombuffer(pcm,dtype=np.uint8).astype(float)-128)/128
    _,_,bins=stft(x,fs=RATE,nperseg=256,noverlap=192,boundary='zeros')
    return x,np.abs(bins)

def compare(reference,decoded):
    x,a=reference;y,b=spectrum(decoded)
    spectral=float(np.sum((a-b)**2))/max(float(np.sum(a*a)),1e-10)
    floor=max(float(a.max())*10**(-50/20),1e-7)
    error=20*np.log10(np.maximum(b,floor)/np.maximum(a,floor));active=a>floor
    log_db=float(np.sqrt(np.mean(error[active]**2))) if active.any() else 0.
    waveform=float(np.sum((x-y)**2))/max(float(np.sum(x*x)),1e-10)
    loss=.60*spectral+.25*(log_db/30)**2+.15*waveform
    return dict(loss=loss,grade=100/(1+loss),spectral_nmse=spectral,
                log_spectral_rmse_db=log_db,waveform_nmse=waveform)

def planes():
    text=(R/'platform/sfa2/mixer/generated/three_luts.inc').read_text()
    def plane(name):
        part=text.split(name+':',1)[1].split('.section',1)[0]
        return [int(v) for line in part.splitlines() if '.byte' in line for v in line.split('.byte')[1].split(',') if v.strip()]
    return plane('audio_aux_delta'),plane('audio_aux_next')

def decode(packed,count):
    delta,nxt=planes();state=0;acc=128;out=bytearray()
    for byte in packed:
        for shift in (0,2,4,6):
            index=state*2|((byte>>shift)&3)
            acc=(acc+delta[index])&255;state=nxt[index];out.append(acc)
    return bytes(out[:count])

def wav(path,pcm):
    with wave.open(str(path),'wb') as w:
        w.setparams((1,1,RATE,len(pcm),'NONE','uncompressed'));w.writeframes(pcm)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,default=R/'build/audio-filter-search')
    p.add_argument('--apply',action='store_true')
    p.add_argument('--targets',type=Path,help='Cleaned/leveled target manifest, scored separately from original PCM')
    p.add_argument('--cutoffs',type=int,nargs='+',default=[1000,1500,2000,3000,4000,5000,6000,6500])
    args=p.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    assert all(0<hz<RATE/2 for hz in args.cutoffs)
    original=json.loads((R/'reference/audio/original-manifest.json').read_text())
    targets=json.loads(args.targets.read_text()) if args.targets else original
    assert len(targets['clips'])==len(original['clips'])==24
    baseline=(R/'reference/audio/original-adpcm2.dat').read_bytes()
    assert hashlib.sha256(baseline).hexdigest()==original['packed_sha256']
    entries=[int(v) for line in (R/'reference/audio/original-sfx-dir.inc').read_text().splitlines() if ',' in line
             for v in line.split('//')[0].strip().strip(',').split(',')]
    payload=bytearray(baseline);results=[]
    for i,row in enumerate(original['clips']):
        pcm=(R/row['file']).read_bytes();assert hashlib.sha256(pcm).hexdigest()==row['sha256']
        end,size=entries[i*2:i*2+2];old=baseline[end-size:end]
        assert encode_precedent(pcm,2)==old,'Baseline must match the original production encoder'
        assert decode(old,len(old)*4)==decode_precedent(old,2,len(old)*4),'Codec and AVR tables disagree'
        target=targets['clips'][i];assert target['name']==row['name']
        reference=(R/target['file']).read_bytes()
        assert len(reference)==len(pcm) and hashlib.sha256(reference).hexdigest()==target['sha256']
        ref=spectrum(reference)
        def candidate(name,packed,input_pcm):
            assert len(packed)==size
            decoded=decode(packed,len(pcm))
            return dict(name=name,**compare(ref,decoded)),packed,decoded,input_pcm
        choices=[candidate('existing',old,pcm),candidate('unfiltered',encode_precedent(reference,2),reference)]
        x=np.frombuffer(reference,dtype=np.uint8).astype(float)-128
        for hz in args.cutoffs:
            for order in (2,4):
                filtered=sosfiltfilt(butter(order,hz,fs=RATE,output='sos'),x)
                filtered=np.clip(np.rint(filtered+128),0,255).astype(np.uint8).tobytes()
                choices.append(candidate(f'butterworth-{order}-{hz}Hz',encode_precedent(filtered,2),filtered))
        selected,packed,decoded,input_pcm=min(choices,key=lambda c:c[0]['loss'])
        assert selected['loss']<=choices[0][0]['loss']+1e-12
        payload[end-size:end]=packed
        stem=args.out/row['name']
        wav(str(stem)+'-original.wav',pcm);wav(str(stem)+'-reference.wav',reference)
        wav(str(stem)+'-before.wav',choices[0][2]);wav(str(stem)+'-best.wav',decoded)
        (args.out/(row['name']+'-selected.raw')).write_bytes(input_pcm)
        results.append(dict(index=i,name=row['name'],samples=len(pcm),packed_bytes=size,
            selected_input_file='data/sfx-preprocessed/'+row['name']+'.raw',
            reference_sha256=target['sha256'],original_sha256=row['sha256'],selected_input_sha256=hashlib.sha256(input_pcm).hexdigest(),
            packed_sha256=hashlib.sha256(packed).hexdigest(),baseline=choices[0][0],selected=selected,
            candidates=[c[0] for c in choices]))
        print(row['name'],selected['name'],round(choices[0][0]['grade'],2),'->',round(selected['grade'],2),flush=True)
    effects_bytes=max(entries[::2]);assert effects_bytes==50609
    assert len(payload)==len(baseline)
    assert payload[effects_bytes:]==baseline[effects_bytes:],'Preserve legacy tail outside runtime effects bank'
    (args.out/'BARB-SND.DAT').write_bytes(payload)
    report=dict(passed=True,rate=RATE,format='precedent-scaling ADPCM2',bytes=len(payload),effects_bank_bytes=effects_bytes,
        preserved_tail_bytes=len(payload)-effects_bytes,effects=24,
        sha256=hashlib.sha256(payload).hexdigest(),baseline_sha256=original['packed_sha256'],
        metric='.60 spectral NMSE + .25 (log spectral RMSE dB / 30)^2 + .15 waveform NMSE',
        validated_perceptual_model=False,unchanged_sources=True,rate_lengths_gain_unchanged=not bool(args.targets),
        rate_lengths_unchanged=True,mastered_targets=bool(args.targets),
        target_manifest=args.targets.as_posix() if args.targets else 'reference/audio/original-manifest.json',
        zero_phase=True,baseline_wins_ties=True,cutoffs_hz=args.cutoffs,orders=[2,4],
        candidates_per_clip=2+len(args.cutoffs)*2,improved_clips=sum(r['selected']['name']!='existing' for r in results),
        numpy_version=np.__version__,scipy_version=scipy.__version__,
        script_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),results=results)
    (args.out/'filter-search.json').write_text(json.dumps(report,indent=2)+'\n')
    if args.apply:
        shutil.copyfile(args.out/'BARB-SND.DAT',R/'data/BARB-SND.DAT')
        shutil.copyfile(args.out/'filter-search.json',R/'data/sfx-filter-search.json')
        (R/'data/sfx-preprocessed').mkdir(exist_ok=True)
        for row in results:
            shutil.copyfile(args.out/(row['name']+'-selected.raw'),R/row['selected_input_file'])
            wav(args.out/(row['name']+'-best-padded.wav'),decode(payload[entries[row['index']*2]-row['packed_bytes']:entries[row['index']*2]],row['packed_bytes']*4))
    print('Selected',report['improved_clips'],'improved clips; bank remains',len(payload),'bytes')

if __name__=='__main__':main()
