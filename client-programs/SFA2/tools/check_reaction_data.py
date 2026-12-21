"""Verify linked reaction scripts/shapes and the actual Ken fireball fix."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo'
r=json.loads((ROOT/'build/recovered-combat/reaction-runtime.json').read_text())
sym={p[-1]:int(p[0],16) for l in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
meta=json.loads((OUT/'assets.json').read_text());rom=(OUT/'WALK.DAT').read_bytes()
sym={n:meta['fighter_tables_offset']+v['offset'] for n,v in meta['fighter_tables'].items()}
tables={'reaction_profiles':b''.join(bytes(x) for x in r['profiles']),
        'reaction_frames':b''.join(bytes(x) for x in r['frames']),
        'reaction_shapes':b''.join(b''.join(struct.pack('<bbbB',*b) for b in boxes)+bytes([mask]) for mask,boxes in r['shapes'])}
for n,raw in tables.items():assert rom[sym[n]:sym[n]+len(raw)]==raw,n
m=json.loads((ROOT/'build/recovered-combat/motion-pose-mapping.json').read_text())
assert m['ken/96']['library_pose']!=m['ken/97']['library_pose']
assert (ROOT/f"build/extracted/ken/pose-{m['ken/96']['library_pose']:03}.png").read_bytes()!=(ROOT/f"build/extracted/ken/pose-{m['ken/97']['library_pose']:03}.png").read_bytes()
for phase in range(3):
    data=json.loads((ROOT/'build/recovered-combat/motion-profiles.json').read_text());start,count=data['profiles'][12+phase]
    assert m['ken/97']['library_pose'] in [x[0] for x in data['frames'][start:start+count]]
report=dict(passed=True,spi_bytes_verified=sum(map(len,tables.values())),ken_fireball_release_pose=m['ken/97']['library_pose'],rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest())
(OUT/'reaction-data-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
