"""Pin release module source to the tested deployed baseline plus ordering fix.

The development tree also contains newer, unrelated SETTLE protocol work.
Keep that work in development; this release preserves the deployed protocol.
"""
from pathlib import Path
import io,tarfile
r=Path('/home/ubuntu/releases/rcf1-gp-sync-20261024')
baseline=r.parent/'rcf1-load-progress-20261024/rcf1-build11-source.tar.gz'
prefix='uzenet-master/custom-firmware/'
entries=[]
with tarfile.open(baseline) as old:
 for item in old:
  if item.isfile() and item.name.startswith(prefix):entries.append((item,old.extractfile(item).read()))
assert entries
fw=r/'source/uzenet-master/custom-firmware'
patches={prefix+'src/un_endpoint.c':(fw/'upstream/esp-at/main/un/un_endpoint.c').read_bytes(),
 prefix+'include/un_endpoint.h':(fw/'upstream/esp-at/main/un/un_endpoint.h').read_bytes()}
archive=r/'rcf1-build12-source.tar.gz';temporary=r/'source-pinned.tar.gz'
helpers={name:r/name for name in ('verify_gp_sync_release.py','pin_gp_sync_module_source.py')}
with tarfile.open(archive) as old,tarfile.open(temporary,'w:gz') as new:
 for item in old:
  if item.name.startswith(prefix):continue
  if item.name in ('uzenet-master/client-programs/RCF1/tools/'+name for name in helpers):continue
  new.addfile(item,old.extractfile(item) if item.isfile() else None)
 for item,data in entries:
  data=patches.get(item.name,data);item.size=len(data)
  target=r/'source'/item.name;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
  new.addfile(item,io.BytesIO(data))
 for name,path in helpers.items():new.add(path,arcname='uzenet-master/client-programs/RCF1/tools/'+name)
temporary.replace(archive)
print('Pinned shared module to deployed baseline plus snapshot ordering fix; development files untouched.')
