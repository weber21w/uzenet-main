"""Guard cleanup against silence, clipping, DC and excessive transient loss."""
from pathlib import Path
import hashlib,json,sys,wave
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import numpy as np
from master_sfx import R,RATE,PEAK,denoise,level
from adpcm_codec import decode_precedent
rng=np.random.default_rng(612);t=np.arange(16384)/RATE
clean=30*np.sin(2*np.pi*750*t);clean[:2048]=clean[-2048:]=0
noise=rng.normal(0,3,len(t));noisy=clean+noise
processed=denoise(noisy)
region=slice(256,-256)
before=float(np.mean((noisy[region]-clean[region])**2))
after=float(np.mean((processed[region]-clean[region])**2))
assert after<before*.85,('Known noisy signal must improve',before,after)
assert np.max(np.abs(denoise(np.zeros(2048))))==0
assert np.sqrt(np.mean(denoise(np.full(4096,12.))**2))<.01
tone=30*np.sin(2*np.pi*750*t)
assert np.sqrt(np.mean(denoise(tone)[512:-512]**2))>.9*np.sqrt(np.mean(tone**2))
burst=np.zeros(4096);burst[1800:1850]=60*np.sin(2*np.pi*1000*np.arange(50)/RATE)
assert np.max(np.abs(denoise(burst)))>np.max(np.abs(burst))*.7
for n in (1,20,825,1024,4096):
    x=rng.normal(0,2,n);y=denoise(x);z,gain=level(y)
    assert len(z)==n and np.all(np.isfinite(z)) and np.max(np.abs(z))<=PEAK
    assert 0<=gain<=12.000001
manifest=json.loads((R/'data/sfx-mastered/manifest.json').read_text())
original=json.loads((R/'reference/audio/original-manifest.json').read_text())
old_pack=(R/'reference/audio/build12-adpcm2.dat').read_bytes()
new_pack=(R/'data/BARB-SND.DAT').read_bytes();end=0;levels=[];matched=0
for row,old in zip(manifest['clips'],original['clips']):
    source=(R/old['file']).read_bytes();target=(R/row['file']).read_bytes()
    assert hashlib.sha256(source).hexdigest()==old['sha256']==row['original_sha256']
    assert hashlib.sha256(target).hexdigest()==row['sha256']
    assert len(source)==len(target)==old['samples']
    y=np.frombuffer(target,dtype=np.uint8).astype(float)-128
    assert np.max(np.abs(y))<=PEAK and target[0]==target[-1]==128
    assert row['target']['rms_dbfs']>row['before']['rms_dbfs']+.5,row['name']
    size=(len(source)+3)//4;end+=size;values=[]
    for packed in (old_pack,new_pack):
        a=np.frombuffer(decode_precedent(packed[end-size:end],2,len(source)),dtype=np.uint8).astype(float)-128
        values.append(float(np.sqrt(np.mean((a-a.mean())**2))))
    delta=20*np.log10(values[1]/values[0]);assert delta>.5,(row['name'],delta)
    levels.append(dict(name=row['name'],decoded_ac_level_change_db=float(delta)))
    preview=R/'build/audio-mastering-search'
    if (preview/'index.html').exists():
        rms=[]
        for suffix in ('published12-matched','best-matched'):
            with wave.open(str(preview/(row['name']+'-'+suffix+'.wav'))) as w:
                assert w.getsampwidth()==2 and w.getnframes()==len(source) and w.getframerate()==RATE
                a=np.frombuffer(w.readframes(w.getnframes()),dtype='<i2').astype(float)
                assert np.max(np.abs(a))<32767
                rms.append(float(np.sqrt(np.mean(a*a))))
        assert abs(20*np.log10(rms[1]/rms[0]))<.05
        matched+=1
result=dict(passed=True,clips=24,synthetic_noise_error_before=before,synthetic_noise_error_after=after,
    synthetic_snr_improvement_db=10*np.log10(before/after),original_sources_unchanged=True,
    lengths_unchanged=True,peak_bound=PEAK,transients_retained=True,
    decoded_levels=levels,level_matched_preview_pairs=matched,
    bank_sha256=hashlib.sha256(new_pack).hexdigest(),
    rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/sfx-mastering-check.json').write_text(json.dumps(result,indent=2)+'\n')
print(result)
