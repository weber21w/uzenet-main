"""Reduce featured-source hiss, then grade actual fixed-size ADPCM2 outputs.

Normal ROM builds pack the committed sound bank; this explicit offline tool
preserves clip lengths, directory offsets, gains, mixer code and all graphics.
"""
from pathlib import Path
import argparse,hashlib,json,re,shutil
import numpy as np
from scipy.signal import butter,sosfiltfilt,stft,istft
from scipy.ndimage import median_filter,uniform_filter
from master_sfx import stats
from optimize_sfx_filters import decode,compare,spectrum,wav,RATE,planes
from adpcm_codec import encode_precedent,decode_precedent
R=Path(__file__).resolve().parents[1]
DELTA,NEXT=planes()

def close_loop(pcm):
    """Finish the quiet tail at the decoder's exact initial accumulator/state.

    The runtime repeats bytes without resetting ADPCM state. A merely silent
    PCM endpoint can otherwise accumulate DC on each repetition.
    """
    packed=encode_precedent(pcm,2);tail=64;prefix=packed[:-tail//4]
    acc=128;state=0
    for byte in prefix:
        for shift in (0,2,4,6):
            index=state*2|((byte>>shift)&3);acc=(acc+DELTA[index])&255;state=NEXT[index]
    paths={(acc,state):(0,[])}
    for k in range(tail):
        following={}
        for (a,s),(cost,path) in paths.items():
            choices=range(4)
            if k>=tail-3:
                # The final source sample and its two padding samples are 128.
                slope=(DELTA[s*2+2]+DELTA[s*2+3])//2
                up=a<128;middle=(a+(slope if up else -slope))&255
                choices=[(int(up)<<1)|int(middle<128)]
            for code in choices:
                index=s*2|code;delta=DELTA[index];delta=delta if delta<128 else delta-256
                b=a+delta
                if abs(b-128)>12:continue
                key=(b,NEXT[index]);score=cost+(b-128)**2
                if key not in following or score<following[key][0]:following[key]=(score,path+[b])
        paths=following
    assert (128,0) in paths,'No quiet loop-closing tail found'
    ending=paths[(128,0)][1]
    ending[-3:]=[128]*3
    full=pcm+bytes([pcm[-1]])*((-len(pcm))%4)
    result=(full[:-tail]+bytes(ending))[:len(pcm)]
    encoded=encode_precedent(result,2);a=128;s=0
    for byte in encoded:
        for shift in (0,2,4,6):
            index=s*2|((byte>>shift)&3);a=(a+DELTA[index])&255;s=NEXT[index]
    assert (a,s)==(128,0),'Encoded loop did not return to its initial state'
    return result,encoded

def clean(x,strength,cutoff):
    x=sosfiltfilt(butter(2,80,fs=RATE,btype='highpass',output='sos'),x)
    _,_,z=stft(x,fs=RATE,nperseg=512,noverlap=384,boundary='zeros')
    power=np.abs(z)**2
    # Estimate broad-band noise from quiet frames; smooth away bell partials
    # so the decaying musical tones are not learned as noise.
    energy=power.sum(axis=0)
    quiet=np.argsort(energy)[1:1+max(4,len(energy)//6)]
    noise=np.median(power[:,quiet],axis=1)/np.log(2)
    noise=median_filter(noise,size=9,mode='nearest')
    mask=np.sqrt(np.maximum(1-strength*noise[:,None]/np.maximum(power,1e-15),10**(-22/10)))
    mask=uniform_filter(mask,size=(3,3),mode='nearest')
    _,y=istft(z*mask,fs=RATE,nperseg=512,noverlap=384,boundary=True)
    y=sosfiltfilt(butter(4,cutoff,fs=RATE,output='sos'),y[:len(x)])
    return y

def match_active(y,reference,active):
    target=np.sqrt(np.mean(reference[active]**2));lo,hi=.1,32.
    for _ in range(40):
        mid=(lo+hi)/2;z=96*np.tanh(y*mid/96)
        if np.sqrt(np.mean(z[active]**2))<target:lo=mid
        else:hi=mid
    y=96*np.tanh(y*(lo+hi)/2/96)
    fade=min(round(RATE*.004),len(y)//4)
    y[:fade]*=np.linspace(0,1,fade);y[-fade:]*=np.linspace(1,0,fade)
    return np.clip(np.rint(y+128),0,255).astype(np.uint8).tobytes()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,default=R/'build/featured-sfx-cleanup')
    p.add_argument('--apply',action='store_true');args=p.parse_args();out=args.out;out.mkdir(exist_ok=True)
    original=json.loads((R/'reference/audio/original-manifest.json').read_text())
    current=(R/'data/BARB-SND.DAT').read_bytes()
    baseline=out/'BARB-SND-before.DAT'
    if not baseline.exists():baseline.write_bytes(current)
    bank_before=baseline.read_bytes();bank=bytearray(current)
    assert len(bank_before)==len(current)
    entries=[int(v) for line in (R/'data/sfx-dir.inc').read_text().splitlines() if re.match(r'^\d+,\d+,',line)
             for v in line.split('//')[0].strip().strip(',').split(',')]
    results=[];ranges=[]
    for i,row in enumerate(original['clips']):
        if row['name'] not in ('bell','prepare'):continue
        name=row['name'];n=row['samples'];end,size=entries[i*2:i*2+2];start=end-size;ranges.append((start,end))
        raw=(R/row['file']).read_bytes();assert hashlib.sha256(raw).hexdigest()==row['sha256']
        x=np.frombuffer(raw,dtype=np.uint8).astype(float)-128
        before=decode(bank_before[start:end],n);old=np.frombuffer(before,dtype=np.uint8).astype(float)-128
        envelope=np.sqrt(uniform_filter(x*x,size=round(RATE*.025),mode='nearest'))
        active=envelope>=np.quantile(envelope,.6);quiet=envelope<=np.quantile(envelope,.15)
        def measures(data):
            a=np.frombuffer(data,dtype=np.uint8).astype(float)-128
            return dict(**stats(a),active_rms=float(np.sqrt(np.mean(a[active]**2))),
                        quiet_rms=float(np.sqrt(np.mean(a[quiet]**2))))
        candidates=[]
        for strength in (1.25,2.,3.):
            cutoff=5000 if name=='bell' else 4000
            target=match_active(clean(x,strength,cutoff),old,active);reference=spectrum(target)
            for hz in (None,2500,3000,4000,5000):
                pcm=target
                if hz is not None:
                    a=np.frombuffer(target,dtype=np.uint8).astype(float)-128
                    a=sosfiltfilt(butter(2,hz,fs=RATE,output='sos'),a)
                    pcm=np.clip(np.rint(a+128),0,255).astype(np.uint8).tobytes()
                # Calibrate through the actual codec so filtering does not
                # quietly turn the voice down again. Retain peak headroom.
                for correction in range(3):
                    if name=='bell':pcm,packed=close_loop(pcm)
                    else:packed=encode_precedent(pcm,2)
                    assert len(packed)==size
                    decoded=decode(packed,n);levels=measures(decoded)
                    ratio=np.sqrt(np.mean(old[active]**2))/levels['active_rms']
                    if abs(20*np.log10(ratio))<.1 or correction==2:break
                    a=(np.frombuffer(pcm,dtype=np.uint8).astype(float)-128)*np.clip(ratio,.8,1.25)
                    pcm=np.clip(np.rint(np.clip(a,-112,112)+128),0,255).astype(np.uint8).tobytes()
                quality=compare(reference,decoded)
                assert np.max(np.abs(np.diff(np.frombuffer(decoded,dtype=np.uint8).astype(int))))<64,'ADPCM accumulator wrapped'
                assert levels['rail_samples']==0
                label=f'noise-{strength:g}-'+('no-prefilter' if hz is None else f'{hz}Hz')
                # Compare encodes against the SAME cleaned target at each
                # noise strength, rather than rewarding reproduction of hiss.
                candidates.append(dict(label=label,strength=strength,prefilter_hz=hz,quality=quality,
                                       levels=levels,pcm=pcm,target=target,packed=packed,decoded=decoded))
        # A moderate noise estimate avoids stripping the bell decay or voice
        # consonants. Choose the codec prefilter by its actual decoded error.
        moderate=[c for c in candidates if c['strength']==2.]
        best=min(moderate,key=lambda c:c['quality']['loss'])
        bank[start:end]=best['packed']
        wav(out/f'{name}-current.wav',before)
        wav(out/f'{name}-clean-adpcm2.wav',best['decoded'])
        wav(out/f'{name}-clean-pcm8.wav',best['target'])
        packed4=encode_precedent(best['target'],4)
        wav(out/f'{name}-clean-adpcm4.wav',decode_precedent(packed4,4,n))
        wav(out/f'{name}-original-pcm8.wav',raw)
        for strength in (1.25,3.):
            alt=min((c for c in candidates if c['strength']==strength),key=lambda c:c['quality']['loss'])
            wav(out/(f'{name}-'+('gentle' if strength==1.25 else 'strong')+'-adpcm2.wav'),alt['decoded'])
        (out/f'{name}-selected.raw').write_bytes(best['pcm'])
        (out/f'{name}-target.raw').write_bytes(best['target'])
        b=measures(before);a=best['levels']
        result=dict(index=i,name=name,samples=n,bank_start=start,bank_end=end,packed_bytes=size,
                    selected=best['label'],quality=best['quality'],before=b,after=a,
                    baseline_quality=compare(spectrum(best['target']),before),
                    quiet_reduction_db=float(20*np.log10(b['quiet_rms']/a['quiet_rms'])),
                    active_level_change_db=float(20*np.log10(a['active_rms']/b['active_rms'])),
                    pcm8_bytes=n,adpcm4_bytes=len(packed4),
                    candidates=[{k:v for k,v in c.items() if k not in ('pcm','target','packed','decoded')} for c in candidates])
        results.append(result);print(name,result['selected'],'quiet reduction',round(result['quiet_reduction_db'],2),'dB',flush=True)
    assert all(a==b or any(lo<=i<hi for lo,hi in ranges) for i,(a,b) in enumerate(zip(current,bank)))
    assert len(bank)==len(bank_before)
    (out/'BARB-SND-clean.DAT').write_bytes(bank)
    report=dict(rate=RATE,format='ADPCM2',changes=results,bank_bytes_unchanged=True,
                other_clips_and_tail_unchanged=True,directory_unchanged=True,mixer_unchanged=True,
                unvalidated_listening_preference=True,sha256=hashlib.sha256(bank).hexdigest(),
                pcm8_extra_spi_bytes=sum(r['pcm8_bytes']-r['packed_bytes'] for r in results),
                adpcm4_extra_spi_bytes=sum(r['adpcm4_bytes']-r['packed_bytes'] for r in results),applied=args.apply)
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    if args.apply:
        (R/'data/BARB-SND.DAT').write_bytes(bank)
        search=json.loads((R/'data/sfx-filter-search.json').read_text())
        master=json.loads((R/'data/sfx-mastered/manifest.json').read_text())
        for r in results:
            target=out/f"{r['name']}-target.raw";selected=out/f"{r['name']}-selected.raw"
            m=master['clips'][r['index']];shutil.copyfile(target,R/m['file'])
            m.update(sha256=hashlib.sha256(target.read_bytes()).hexdigest(),target=stats(np.frombuffer(target.read_bytes(),dtype=np.uint8).astype(float)-128),
                     cleanup='quiet-frame spectral profile, -22dB mask floor, strength 2, 80Hz high-pass, band-limit')
            s=search['results'][r['index']];shutil.copyfile(selected,R/s['selected_input_file'])
            s.update(reference_sha256=m['sha256'],selected_input_sha256=hashlib.sha256(selected.read_bytes()).hexdigest(),
                     packed_sha256=hashlib.sha256(bank[r['bank_start']:r['bank_end']]).hexdigest(),
                     baseline=dict(name='previous-production',**r['baseline_quality']),
                     selected=dict(name=r['selected'],**r['quality']),
                     candidates=[dict(name=c['label'],**c['quality']) for c in r['candidates'] if c['strength']==2.])
        search.update(sha256=report['sha256'],featured_cleanup_report=out.relative_to(R).as_posix()+'/report.json')
        master['featured_cleanup_report']=out.relative_to(R).as_posix()+'/report.json'
        (R/'data/sfx-filter-search.json').write_text(json.dumps(search,indent=2)+'\n')
        (R/'data/sfx-mastered/manifest.json').write_text(json.dumps(master,indent=2)+'\n')

if __name__=='__main__':main()
