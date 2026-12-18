"""Record checked source calendars; this pass changes no asset payload bytes."""
import hashlib,json
from pathlib import Path
from capture_reference import EXPECTED

def generate(out):
 out=Path(out);path=out/'native-torpedo-drain-reference.json';r=json.loads(path.read_text());assert r['source_sha256']==EXPECTED
 m=json.loads((out/'assets.json').read_text());cases=[c for c in r['cases'] if c['root']==582 and c['shot'] is None]
 assert len(cases)==175 and all(c['damage']==min(23,c['initial_hp']) for c in cases)
 assert all(not p.get('rom_patches') for p in r['provenance'])
 entry=dict(native_hp=23,scope='Selected canonical health calendars; pending damage survives owner and victim recovery changes; wider source phases remain open',state=['mk_torpedo_drain'],state_bytes=2,remaining_bits=5,pause_bits=3,reference=path.name,reference_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),source_hp_cases=175)
 if m.get('native_torpedo_drain')!=entry:
  m['native_torpedo_drain']=entry;(out/'assets.json').write_text(json.dumps(m,indent=2))

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
