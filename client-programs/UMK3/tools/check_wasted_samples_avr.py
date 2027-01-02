"""Decode every reachable supplied victim wasted clip through the linked ISR."""
import concurrent.futures,hashlib,json,os,subprocess,sys
from pathlib import Path
from native_picture import asset_dir
from source_wasted_audio import audio,VOICE_BASE
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir().resolve()
sha=hashlib.sha256((OUT/'UMK3.UZE').read_bytes()).hexdigest()
clips=json.loads((OUT/'audio.json').read_text())['clips'];ids=[VOICE_BASE+n for n in audio()['reachable']]
assert ids==[109,110,111,112,115,116,117,118,119,120,121,122]
logs=OUT/'validation-logs';logs.mkdir(exist_ok=True)
def check(pair):
 a,b=pair;name=f'wasted-samples-{a}-{b}.json';report=OUT/name;report.unlink(missing_ok=True)
 with (logs/f'wasted-samples-{a}-{b}.log').open('w') as log:
  result=subprocess.run([sys.executable,str(ROOT/'tools/check_psx_audio.py'),'--all-sync','--sfx',str(a),str(b),'--sfx-bytes','65536','--report',str(report)],cwd=ROOT,env={**os.environ,'UMK3_CHECK_ASSETS':str(OUT)},stdout=log,stderr=subprocess.STDOUT)
 assert result.returncode==0,('full victim-voice decode failed',a,b)
 d=json.loads(report.read_text());assert d['passed'] and d['rom_sha256']==sha and d['sfx_clips']==[a,b] and d['all_sync_slots']
 assert d['decoded_samples'][1:]==[clips[n]['bytes']*4 for n in (a,b)],'decoder truncated a clip'
 print('Full linked victim-voice ISR samples passed:',a,b,flush=True)
 return dict(report=name,sfx_clips=[a,b],decoded_samples=d['decoded_samples'])
with concurrent.futures.ThreadPoolExecutor(2) as pool:results=list(pool.map(check,zip(ids[::2],ids[1::2])))
r=dict(passed=True,uze_sha256=sha,sample_ids=ids,reports=results,all_sync_slots=True,checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),consumer_checker_sha256=hashlib.sha256((ROOT/'tools/check_psx_audio.py').read_bytes()).hexdigest(),scope='All12 reachable source victim wasted samples decoded completely through linked ISR; rings wrap, independent starts and exact EOF. Foreground events and lane priority checked separately.')
(OUT/'wasted-samples-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
