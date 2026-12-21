"""Keep original Sagat throw/escape evidence separate from runtime tests."""
import hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
pack=(O/'WALK.DAT').read_bytes()
base=int((O/'interaction_assets.h').read_text().split('INTERACTION_OFFSET ')[1].split('UL')[0])
report={}
for suffix,index,expected in (('',2,15),('-tech',12,12)):
 p=R/f'build/reference-timing/throw-sagat{suffix}/interaction-steps.bin';raw=p.read_bytes()
 rows=[raw[n+4:n+8196] for n in range(0,len(raw),8196)]
 rows=[r for r in rows if r[0x705]==4 and r[0x707]]
 previous=144;damage=[];release=None
 for i,r in enumerate(rows):
  hp=int.from_bytes(r[0x9be:0x9c0],'little');damage.append(max(0,previous-hp));previous=hp
  if release is None and r[0x985]!=6:release=i
 frames,_,_,vx,vy,count,_,_,_=struct.unpack_from('<HHHhhHBBB',pack,base+index*15)
 assert count==len(rows) and sum(damage)==expected
 assert [pack[base+frames+i*8+7] for i in range(count)]==damage
 assert release is not None
 report['sagat'+suffix]=dict(source_sha256=hashlib.sha256(raw).hexdigest(),source=str(p.relative_to(R)),damage=expected,updates=count,release_update=release,launch=[vx,vy])
report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
(O/'sagat-escape-source-checks.json').write_text(json.dumps(report,indent=2));print(report)
