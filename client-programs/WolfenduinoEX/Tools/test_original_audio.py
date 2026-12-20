"""Validate original resource extraction, mapped overrides, encoded audio and loops."""
from pathlib import Path
import hashlib,json,struct,sys,wave
import numpy as np
from import_original_audio import extract_vswap,audio_chunks
from build_audio import wav_override,RATE
from adpcm_codec import decode_precedent,decode_adpcm4_fast16
R=Path(__file__).resolve().parents[1];O=R/'build/original-audio'
manifest=json.loads((O/'import.json').read_text());audio=json.loads((R/'build/audio/audio.json').read_text())
game=Path(manifest['game_directory'])
for name,digest in manifest['sources'].items():assert hashlib.sha256((game/name).read_bytes()).hexdigest()==digest
samples=extract_vswap((game/'VSWAP.WL6').read_bytes());assert len(samples)==46
for i,expected in enumerate(samples):
    with wave.open(str(O/'digitized'/f'{i:02}.wav'),'rb') as f:
        assert f.getnchannels()==1 and f.getframerate()==7000 and f.getsampwidth()==1
        assert f.readframes(f.getnframes())==expected
# Reject corrupt offsets instead of reading a directory as sample bytes.
corrupt=bytearray((game/'VSWAP.WL6').read_bytes());struct.pack_into('<I',corrupt,6+542*4,len(corrupt)+1)
try:extract_vswap(corrupt)
except ValueError:pass
else:raise AssertionError('Accepted invalid sample bounds')
assert len(manifest['sfx'])==len(audio['effects'])==38
assert sum(r['kind']=='digitized' for r in manifest['sfx'])==19
assert len(manifest['music'])==len(audio['music'])==23
for row in manifest['sfx']+manifest['music']:
    assert hashlib.sha256((R/row['wav']).read_bytes()).hexdigest()==row['sha256']
metrics=[];blob=(R/'build/audio/sfx.ad2').read_bytes();assert len(blob)==audio['sfx_bytes']<=0x20000
for row in audio['effects']:
    name=row['name'].removeprefix('wolf_sfx_');pcm,_=wav_override('sfx',name,b'')
    data=blob[row['offset']:row['offset']+row['bytes']]
    assert len(data)==row['bytes'] and row['samples']==len(pcm)
    actual=decode_precedent(data,2,len(pcm));x=np.frombuffer(pcm,np.uint8).astype(float);y=np.frombuffer(actual,np.uint8).astype(float)
    rmse=float(np.sqrt(np.mean((x-y)**2)));assert rmse<12,(name,rmse)
    metrics.append(dict(name=name,rmse=rmse,max_error=float(np.max(abs(x-y)))))
    if name in ('OPENDOORSND','HALTSND'):
        dest=O/'previews'/f'{name}-adpcm.wav';dest.parent.mkdir(exist_ok=True)
        with wave.open(str(dest),'wb') as f:f.setnchannels(1);f.setsampwidth(1);f.setframerate(RATE);f.writeframes(actual)
for index,row in enumerate(audio['music']):
    pcm,_=wav_override('music',row['name'].removesuffix('_mus'),b'');loop=row['loop_sample'];cut=row['loop_byte']
    data=(R/f'build/audio/music{index:02}.ad4').read_bytes()
    assert 0<loop<len(pcm) and cut==(loop+1)//2
    assert len(data)==row['bytes']==cut+(len(pcm)-loop+1)//2
    for label,encoded,expected in [('intro',data[:cut],pcm[:loop]),('loop',data[cut:],pcm[loop:])]:
        count=min(RATE*2,len(expected));decoded=decode_adpcm4_fast16(encoded,count)
        x=np.frombuffer(expected[:count],np.uint8).astype(float);y=np.frombuffer(decoded,np.uint8).astype(float)
        rmse=float(np.sqrt(np.mean((x-y)**2)));assert rmse<8,(row['name'],label,rmse)
    if index==0:
        decoded=decode_adpcm4_fast16(data[:cut],RATE*15)
        with wave.open(str(O/'previews/e1m1-adpcm.wav'),'wb') as f:f.setnchannels(1);f.setsampwidth(1);f.setframerate(RATE);f.writeframes(decoded)
report=dict(passed=True,original_files_unchanged=True,raw_digitized_effects=46,mapped_unique_effects=38,
    mapped_digitized=19,mapped_adlib=19,sfx_slots=audio['sfx_slots'],music_slots=23,sfx_bytes=len(blob),
    largest_music_bytes=max(r['bytes'] for r in audio['music']),sfx_error_metrics=metrics)
(O/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS: original files unchanged; 46 exact PCM extractions; 38 mapped effects / 51 slots; 23 original music tracks; codec quality and intro/loop boundaries')
