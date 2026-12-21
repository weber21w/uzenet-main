"""Release gate for natural streaming playback and held-Start skips."""
import json,os,subprocess,sys,hashlib
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';cases=[]
for skip in (0,-1,49,0):
 env={**os.environ,'INTRO_SKIP_AFTER':str(skip)} if skip else {k:v for k,v in os.environ.items() if k!='INTRO_SKIP_AFTER'}
 if len(cases)==3:env['INTRO_BUFFER_PRESSURE']='1'
 subprocess.run([sys.executable,str(R/'tools/check_streaming_intro.py')],env=env,check=True)
 report=json.loads((O/('stream-skip-checks.json' if skip else 'stream-checks.json')).read_text())
 assert report['passed'];cases.append({k:v for k,v in report.items() if k!='samples'})
sha=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest()
assert all(c['rom_sha256']==sha for c in cases)
(O/'intro-checks.json').write_text(json.dumps(dict(passed=True,rom_sha256=sha,cases=cases),indent=2))
