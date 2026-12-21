"""Match renamed mono FLACs to verified GENH conversions by decoded PCM hash."""
import json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];D=R/'assets/music/flac'
old=json.loads((D/'conversion-checks.json').read_text());by_hash={}
for p in sorted(D.glob('*.flac')):
 digest=subprocess.check_output(['ffmpeg','-v','error','-i',str(p),'-map','0:a:0','-c:a','pcm_s16le','-f','hash','-hash','sha256','-'],text=True).strip().split('=')[1]
 by_hash.setdefault(digest,[]).append(p.name)
mapping={};missing=[]
for f in old['files']:
 matches=by_hash.get(f['decoded_pcm_sha256'],[])
 if not matches:missing.append(f['source']);continue
 mapping[Path(f['source']).stem]=f['output'] if f['output'] in matches else matches[0]
report=dict(passed=not missing,files=mapping,missing=missing,verification='Decoded signed 16-bit mono PCM SHA-256 matches original conversion checks')
(R/'assets/music/flac-source-map.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(dict(passed=not missing,matched=len(mapping),missing=missing)))
assert not missing
