"""Decode every reachable supplied quick-attack clip through the linked ISR."""
import concurrent.futures,hashlib,json,os,subprocess,sys
from pathlib import Path
from native_picture import asset_dir
from source_quick_audio import audio,VOICE_BASE
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir().resolve()
sha=hashlib.sha256((OUT/'UMK3.UZE').read_bytes()).hexdigest()
clips=json.loads((OUT/'audio.json').read_text())['clips'];ids=[VOICE_BASE+n for n in audio()['reachable']]
assert ids==[95,96,97,98,101,102,103,104,107,108]
logs=OUT/'validation-logs';logs.mkdir(exist_ok=True)
def check(pair):
 a,b=pair;name=f'audio-full-{a}-{b}-checks.json';report=OUT/name;report.unlink(missing_ok=True)
 with (logs/f'audio-full-{a}-{b}.log').open('w') as log:
  result=subprocess.run([sys.executable,str(ROOT/'tools/check_psx_audio.py'),'--sfx',str(a),str(b),'--sfx-bytes','65536','--report',str(report)],cwd=ROOT,env={**os.environ,'UMK3_CHECK_ASSETS':str(OUT)},stdout=log,stderr=subprocess.STDOUT)
 assert result.returncode==0,('full quick-voice decode failed',a,b)
 d=json.loads(report.read_text());assert d['passed'] and d['rom_sha256']==sha and d['sfx_clips']==[a,b]
 assert d['decoded_samples'][1:]==[clips[n]['bytes']*4 for n in (a,b)],'decoder truncated a clip'
 print('Full linked quick-voice ISR samples passed:',a,b,flush=True)
 return dict(report=name,sfx_clips=[a,b],decoded_samples=d['decoded_samples'])
with concurrent.futures.ThreadPoolExecutor(2) as pool:results=list(pool.map(check,zip(ids[::2],ids[1::2])))
r=dict(passed=True,uze_sha256=sha,sample_ids=ids,reports=results,scope='All10 reachable source quick-attack samples decoded completely through linked ISR; rings wrap, independent starts and exact EOF. Foreground events and lane priority checked separately.')
(OUT/'quick-samples-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
