"""Check live storage coverage and byte-identical incremental slide packing."""
import hashlib,json,re,shutil,struct,tempfile
from pathlib import Path

def verify(out):
 from install_slide_recovery import generate as install
 from precolor_reptile import generate as color
 from fighter_load_map import generate as loading
 from compact_walk import generate as walking
 from install_torpedo_recoil import generate as torpedo
 from install_torpedo_miss import generate as miss
 from compact_combat_bitmaps import generate as compact
 from install_torpedo_hit import generate as hit
 from install_torpedo_hit_recoil import generate as hit_recoil
 from install_recovery_audio import generate as recovery_audio
 from install_torpedo_partial import generate as partial
 out=Path(out);meta=json.loads((out/'assets.json').read_text());blob=(out/'MK.DAT').read_bytes()
 layout=json.loads((out/'sweep-recovery-layout.json').read_text());poses=meta['poses']+meta['combat_poses'];live=[]
 for p in poses:
  a=p['offset'];z=a+(p['width']+4)*p.get('height',84)
  if a<len(blob):live.append((a,z))
 live.extend((p['offset'],p['offset']+p['bytes']) for p in meta['reptile_inline_records'])
 tables=[(meta['packed_pose_directory'],meta['packed_pose_directory']+8*len(poses)),
         (layout['descriptor_address'],layout['descriptor_address']+layout.get('directory_rows',8)*layout['recovery_modes']*layout['descriptor_stride']),
         (meta['contact_windows']['address'],meta['contact_windows']['address']+210)]
 for f in range(8):
  for mode in range(4,layout['recovery_modes']):
   if not layout['tables']['lengths'][f][mode]:continue
   a=layout['tables']['addresses'][f][mode]
   if mode>=9:
    e=next(e for e in meta['native_torpedo_hit']['tables'] if e['fighter']==f and e['lethal']==(mode==10));n=e['bytes']
   else:n=(4 if mode==8 else 3)*layout['tables']['lengths'][f][mode]
   tables.append((a,a+n))
 if 'walk_run_table' in meta:
  e=meta['walk_run_table'];tables.append((e['address'],e['address']+e['bytes']))
 if 'native_torpedo_miss' in meta:
  e=meta['native_torpedo_miss'];tables.append((e['address'],e['address']+e['bytes']))
 if 'native_torpedo_hit' in meta:
  for key in ('mechanics_index','idle_lookup','dizzy_lookup','motion'):
   e=meta['native_torpedo_hit'][key];tables.append((e['address'],e['address']+e['bytes']))
 if 'native_torpedo_hit_recoil' in meta:
  for e in meta['native_torpedo_hit_recoil']['tables']:tables.append((e['address'],e['address']+e['bytes']))
 if 'native_torpedo_partial' in meta:
  e=meta['native_torpedo_partial']
  for key in ('held','motion','recoil'):tables.append((e[key+'_address'],e[key+'_address']+e[key+'_bytes']))
 for a,z in tables:
  assert all(z<=left or a>=right for left,right in live),('Tables overlap images',a,z)
 for a,z in meta['packed_free_spans']:
  assert a<z and all(z<=left or a>=right for left,right in live+tables),('Free span overlaps live storage',a,z)
 spans=sorted(meta['packed_free_spans']);assert all(spans[i][1]<=spans[i+1][0] for i in range(len(spans)-1))
 assert sum(z-a for a,z in spans)==meta['packed_unused_bytes']
 mask=[]
 for n,m in json.loads((out/'fighter-load-map.json').read_text())['runs']:mask.extend([m]*n)
 for a,z in tables:assert all(mask[s]&128 for s in range(a//512,(z-1)//512+1)),('Timeline/descriptor not shared',a,z)
 files=('MK.DAT','assets.json','REPTILE.DAT','reptile.json','combat_assets.h','recovery_assets.h','contact_windows.h','fighter-load-map.json','dynamics_assets.h','dynamics-reference.json','walk_packed.h','torpedo_miss_assets.h','torpedo_hit_assets.h')
 with tempfile.TemporaryDirectory(prefix='mk-slide-storage-') as tmp:
  target=Path(tmp)
  for p in out.iterdir():
   if p.is_file() and p.suffix.lower() in ('.json','.h','.dat'):shutil.copy2(p,target/p.name)
  def hashes():return {n:hashlib.sha256((target/n).read_bytes()).hexdigest() for n in files}
  before=hashes();walking(target);install(target);torpedo(target);miss(target);compact(target);hit(target);hit_recoil(target);partial(target);recovery_audio(target);color(target);loading(target);assert hashes()==before,'Incremental packing consumed/moved storage'
 report=dict(passed=True,rom_sha256=hashlib.sha256((out/'MORTALK1.UZE').read_bytes()).hexdigest(),files=before,
             packed_free_bytes=meta['packed_unused_bytes'],tables_shared=True,live_storage_disjoint=True)
 (out/'slide-idempotence-checks.json').write_text(json.dumps(report,indent=2));return report

if __name__=='__main__':print(json.dumps(verify(Path(__file__).resolve().parents[1]/'build/actors'),indent=2))
