"""Summarize only network evidence matching the current ROM."""
from pathlib import Path
import hashlib,json,sys
root=Path(__file__).resolve().parents[1]
digest=hashlib.sha256((root/'default/BARBARIA.uze').read_bytes()).hexdigest()
runs=[]
for folder in sys.argv[1:]:
 path=root/'build/network-room'/folder/'results.json';d=json.loads(path.read_text())
 assert d['passed'] and d['rom_sha256']==digest and d['music_underruns']==[0,0]
 n=d['matched_settled_checks'];frames=[(64*(i+1))&255 for i in range(n)]
 assert d['checksum_frames']==[frames,frames]
 assert d['states'][0]==d['states'][1] and len(set(d['states'][0]))==n
 runs.append(dict(evidence=path.relative_to(root).as_posix(),checks=n,
                  simulation_updates=64*n,checksum_frames=frames,music_underruns=d['music_underruns']))
assert runs,'Supply one or more network-room run folders'
out=root/'build/network-validation-summary.json'
out.write_text(json.dumps(dict(passed=True,rom_sha256=digest,runs=runs,
 total_simulation_updates=sum(r['simulation_updates'] for r in runs),
 earlier_connection_failure_resolved=False,hardware_tested=False),indent=2)+'\n')
print(out.read_text())
