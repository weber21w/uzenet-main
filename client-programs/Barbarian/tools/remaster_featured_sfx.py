"""Raise only bell/prepare targets, then select the best actual ADPCM2 encode."""
from pathlib import Path
import hashlib,json,shutil,sys
import numpy as np
from scipy.signal import butter,sosfiltfilt
from master_sfx import denoise,level,stats
from optimize_sfx_filters import spectrum,compare,decode,wav,RATE
from adpcm_codec import encode_precedent
R=Path(__file__).resolve().parents[1];out=R/'build/featured-sfx';out.mkdir(exist_ok=True)
assert not (out/'report.json').exists(),'Keep completed remaster runs immutable'
original=json.loads((R/'reference/audio/original-manifest.json').read_text())
master_path=R/'data/sfx-mastered/manifest.json';master=json.loads(master_path.read_text())
search_path=R/'data/sfx-filter-search.json';search=json.loads(search_path.read_text())
for p in (R/'data/BARB-SND.DAT',master_path,search_path):shutil.copyfile(p,out/p.name)
before=(R/'data/BARB-SND.DAT').read_bytes();bank=bytearray(before);entries=[]
for line in (R/'data/sfx-dir.inc').read_text().splitlines():
 if ',' in line:entries.extend(int(v) for v in line.split('//')[0].strip().strip(',').split(','))
changes=[]
for index,row in enumerate(original['clips']):
 if row['name'] not in ('bell','prepare'):continue
 name=row['name'];end,size=entries[index*2:index*2+2]
 raw=(R/row['file']).read_bytes();assert hashlib.sha256(raw).hexdigest()==row['sha256']
 x=np.frombuffer(raw,dtype=np.uint8).astype(float)-128
 processed=denoise(x);target,gain=level(processed,target_dbfs=-13.,max_gain_db=24.)
 target=np.clip(np.rint(target+128),0,255).astype(np.uint8).tobytes()
 reference=spectrum(target);previous=decode(before[end-size:end],len(raw));choices=[]
 def candidate(label,pcm):
  packed=encode_precedent(pcm,2);assert len(packed)==size
  decoded=decode(packed,len(raw))
  choices.append((compare(reference,decoded),label,packed,decoded,pcm))
 candidate('unfiltered',target)
 for hz in (1000,1500,2000,3000,4000,5000,6000,6500):
  for order in (2,4):
   pcm=sosfiltfilt(butter(order,hz,fs=RATE,output='sos'),np.frombuffer(target,dtype=np.uint8).astype(float)-128)
   candidate(f'butterworth-{order}-{hz}Hz',np.clip(np.rint(pcm+128),0,255).astype(np.uint8).tobytes())
 score,label,packed,decoded,pcm=min(choices,key=lambda c:c[0]['loss'])
 assert len(bank[end-size:end])==len(packed)
 bank[end-size:end]=packed
 master_row=master['clips'][index]
 shutil.copyfile(R/master_row['file'],out/(name+'-master-before.raw'))
 (R/master_row['file']).write_bytes(target)
 master_row.update(sha256=hashlib.sha256(target).hexdigest(),target=stats(np.frombuffer(target,dtype=np.uint8).astype(float)-128),
  applied_gain_db=float(gain),target_rms_dbfs=-13.,max_gain_db=24.)
 selected=search['results'][index]
 selected.update(reference_sha256=master_row['sha256'],selected_input_sha256=hashlib.sha256(pcm).hexdigest(),
  packed_sha256=hashlib.sha256(packed).hexdigest(),baseline=dict(name='previous-production',**compare(reference,previous)),
  selected=dict(name=label,**score),candidates=[dict(name=n,**s) for s,n,*_ in choices])
 (R/selected['selected_input_file']).write_bytes(pcm)
 wav(out/(name+'-before.wav'),previous);wav(out/(name+'-after.wav'),decoded);wav(out/(name+'-target.wav'),target)
 b=stats(np.frombuffer(previous,dtype=np.uint8).astype(float)-128);a=stats(np.frombuffer(decoded,dtype=np.uint8).astype(float)-128)
 assert a['rail_samples']==0 and a['rms_dbfs']>b['rms_dbfs']+3
 changes.append(dict(name=name,before=b,after=a,increase_db=a['rms_dbfs']-b['rms_dbfs'],selected=label,grade=score['grade']))
 assert len(raw)==len(target)==len(decoded)
 assert hashlib.sha256((R/row['file']).read_bytes()).hexdigest()==row['sha256']
search.update(sha256=hashlib.sha256(bank).hexdigest(),featured_remaster=dict(clips=['bell','prepare'],target_dbfs=-13.,max_gain_db=24.))
master['clip_level_overrides']={'bell':dict(target_dbfs=-13.,max_gain_db=24.),'prepare':dict(target_dbfs=-13.,max_gain_db=24.)}
master_path.write_text(json.dumps(master,indent=2)+'\n');search_path.write_text(json.dumps(search,indent=2)+'\n')
(R/'data/BARB-SND.DAT').write_bytes(bank)
changed_ranges=[(entries[i*2]-entries[i*2+1],entries[i*2]) for i,row in enumerate(original['clips']) if row['name'] in ('bell','prepare')]
assert all(a==b or any(lo<=i<hi for lo,hi in changed_ranges) for i,(a,b) in enumerate(zip(before,bank)))
report=dict(changes=changes,other_clips_and_tail_unchanged=True,bytes_unchanged=len(before)==len(bank),
 mixer_gains_unchanged=True,sha256=hashlib.sha256(bank).hexdigest())
(out/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
