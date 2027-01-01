"""Every audible jump voice through the inherited full linked audio ISR."""
import concurrent.futures,hashlib,json,os,subprocess,sys
from pathlib import Path
from native_picture import asset_dir
from source_movement import JUMP_VOICE_BASE,jump_audio
from source_run import reachable_voices
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir()
sha=hashlib.sha256((OUT/'UMK3.UZE').read_bytes()).hexdigest()
clips=json.loads((OUT/'audio.json').read_text())['clips']
ids=reachable_voices(jump_audio(),JUMP_VOICE_BASE)
assert ids==[86,87,89,90,92]
assert all(clips[i]['kind']=='sfx' and 0<clips[i]['bytes']<=65536 for i in ids)
logs=OUT/'validation-logs';logs.mkdir(exist_ok=True)
def check(pair):
    a,b=pair;name=f'audio-full-{a}-{b}-checks.json';report=OUT/name;report.unlink(missing_ok=True)
    with (logs/f'audio-full-{a}-{b}.log').open('w') as log:
        result=subprocess.run([sys.executable,str(ROOT/'tools/check_psx_audio.py'),'--sfx',str(a),str(b),'--sfx-bytes','65536','--report',str(report)],
            cwd=ROOT,env={**os.environ,'UMK3_CHECK_ASSETS':str(OUT)},stdout=log,stderr=subprocess.STDOUT)
    assert result.returncode==0,('full jump decode failed',a,b)
    d=json.loads(report.read_text());assert d['passed'] and d['rom_sha256']==sha and d['sfx_clips']==[a,b]
    assert d['decoded_samples'][1:]==[clips[a]['bytes']*4,clips[b]['bytes']*4],'decoder check truncated a clip'
    print('Full linked ISR jump samples passed:',a,b,d['decoded_samples'][1:],flush=True)
    return dict(report=name,sfx_clips=[a,b],decoded_samples=d['decoded_samples'])
pairs=[(ids[i],ids[min(i+1,len(ids)-1)]) for i in range(0,len(ids),2)]
with concurrent.futures.ThreadPoolExecutor(3) as pool:results=list(pool.map(check,pairs))
report=dict(passed=True,uze_sha256=sha,sample_ids=ids,reports=results,
    scope='All five reachable converted jump voices through the linked ISR; ring wrap, independent start and exact EOF. Native robot group is silent; foreground timing/routing use separate checks.')
(OUT/'jump-samples-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
