"""Reconstruct converted clips independently from the supplied disc sources.

This checker never imports the exporter or its caches. It verifies the full
encoded banks, including music length, pitch-rate conversion and clip tables.
"""
import hashlib,json,subprocess,sys
from pathlib import Path
import numpy as np
from native_picture import asset_dir
from psx_assets import Disc
from psx_audio import SoundBank
ROOT=Path(__file__).resolve().parents[1];out=asset_dir()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
from audio_codec import encode_precedent,decode_precedent,decode_adpcm4_fast16
from audio_encode4 import encode4_continuous

meta=json.loads((out/'audio.json').read_text());assert meta['sample_rate']==15734
blob=(out/'AUDIO.DAT').read_bytes();disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));bank=SoundBank(disc);cases=[]
try:
 for index,clip in enumerate(meta['clips']):
  if clip['kind']=='omitted':assert clip['bytes']==0;continue
  assert clip['origin']=='supplied PS1 MK3' and clip['sample_rate']==15734
  if 'sequence' in clip:
   values,source=bank.pcm(clip['sequence'],rate=15734)
   assert source['sample_sha256']==clip['sample_sha256']
  else:
   path=ROOT/'assets/ps1-data'/clip['source']
   with path.open('rb') as f:
    f.seek(clip['cue_start_bytes']+clip['cd_sector_offset']*2352);raw=f.read(clip['source_segment_bytes'])
   assert hashlib.sha256(raw).hexdigest()==clip['source_segment_sha256']
   values=np.frombuffer(subprocess.run(['ffmpeg','-v','error','-f','s16le','-ar','44100','-ac','2','-i','pipe:0','-ac','1','-ar','15734','-f','s16le','-'],input=raw,capture_output=True,check=True).stdout,'<i2').astype(float)
   if clip['kind']=='sfx':
    used=np.flatnonzero(np.abs(values)>max(40,np.max(np.abs(values))*.003))
    if len(used):values=values[max(0,used[0]-15734//100):min(len(values),used[-1]+15734//10)]
   else:
    seconds=len(raw)/176400
    assert abs(len(values)-seconds*15734)<2
  values*=60/max(1,float(np.max(np.abs(values))))
  fade=min(64,len(values)//2);values[:fade]*=np.linspace(0,1,fade);values[-fade:]*=np.linspace(1,0,fade)
  pcm=np.clip(np.rint(values)+128,0,255).astype(np.uint8).tobytes();pcm+=bytes([128])*((-len(pcm))%8)
  assert len(pcm)==clip['samples'] and hashlib.sha256(pcm).hexdigest()==clip['pcm_sha256'],('conversion rate/pitch',index,clip['name'])
  music=clip['kind']=='music'
  encoded=b''.join(encode4_continuous(pcm[n:n+240000]) for n in range(0,len(pcm),240000)) if music else encode_precedent(pcm,2)
  assert len(encoded)==clip['bytes'] and encoded==blob[clip['disk_offset']:clip['disk_offset']+clip['bytes']],('encoded clip',index)
  decoded=b''.join(decode_adpcm4_fast16(encoded[n:n+120000],len(encoded[n:n+120000])*2) for n in range(0,len(encoded),120000)) if music else decode_precedent(encoded,2,len(pcm))
  assert hashlib.sha256(decoded).hexdigest()==clip['decoded_sha256']
  cases.append(dict(id=index,name=clip['name'],samples=len(pcm),sample_rate=15734))
  print('Verified supplied-source resampling/encoding:',index,clip['name'],flush=True)
finally:disc.file.close()
r=dict(passed=True,uze_sha256=hashlib.sha256((out/'UMK3.UZE').read_bytes()).hexdigest(),clips=cases,sample_rate=15734,checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='All nonempty clips reconstructed from original supplied WESS/CD samples and independent codec invocation, no exporter/cache imports; PCM, compressed bank and decoded hashes match. Full-length music excerpts retained. ISR cadence checked separately.')
(out/'audio-resampling-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(dict(passed=True,clips=len(cases),sample_rate=15734))
