"""Validate packaged super records and captured startup pause provenance."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo'
source=json.loads((ROOT/'build/recovered-combat/super-animations.json').read_text())
meta=json.loads((OUT/'assets.json').read_text());pack=(OUT/'WALK.DAT').read_bytes()
blob=(ROOT/'build/recovered-combat/super-frames.bin').read_bytes()
assert blob==b''.join(struct.pack('<BBbBB',*r) for r in source['frames'])
a=meta['super_frames_offset'];assert pack[a:a+len(blob)]==blob
for name,sha in source['source_sha256'].items():assert hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==sha,name
profiles=[]
for k,(first,count) in enumerate(source['profiles']):
 seq=source['frames'][first:first+count];flags=[i+1 for i,r in enumerate(seq) if r[3]&1]
 assert flags==list(range(min(flags),max(flags)+1)) and not (seq[-1][3]&1)
 release=[i+1 for i,r in enumerate(seq) if r[3]&2]
 assert release==([63] if k<3 else [])
 profiles.append(dict(release_ages=release,fighter=k//6,move=k%6,pause_first_age=min(flags),pause_last_age=max(flags),pause_ticks=len(flags)))
combat=b''.join(b''.join(struct.pack('<bbbB',*b) for b in boxes)+bytes([mask]+v[:8]+[v[12]]+v[8:12]+[juggle]) for mask,boxes,v,juggle in source['combat'])
a=meta['super_combat_offset'];assert pack[a:a+len(combat)]==combat
assert len(combat)==31*len(source['combat'])
a=meta['super_background_offset'];assert len(pack[a:a+25600])==25600
assert a+25600==meta['selection_offset']
assert pack[meta['selection_offset']:]==(OUT/'select-backgrounds.bin').read_bytes()
assert meta['super_background_bytes']==25600
assert (OUT/'SFA2.uze').read_bytes()[61952:]==pack
report=dict(passed=True,rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest(),profiles=profiles,records=len(source['frames']),background_spi_bytes=25600,source_files_verified=len(source['source_sha256']))
(OUT/'super-data-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
