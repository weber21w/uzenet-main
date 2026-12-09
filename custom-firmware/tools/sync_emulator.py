"""Refresh CUzeBox's pinned portable firmware and its source hash manifest."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('emulator',type=Path)
root=p.parse_args().emulator.resolve()
source=Path(__file__).resolve().parents[1]
vendor=root/'third_party/uzenet'
manifest=vendor/'snapshot.json'
snapshot=json.loads(manifest.read_text())
snapshot['hash_format']='sha256-lf'
snapshot['files'].update({str(p.relative_to(source)):'' for folder in ('src','include') for p in (source/folder).glob('*') if p.suffix in ('.c','.h')})
for name in snapshot['files']:
    original=source/name
    assert original.is_file(), original
    # Fresh source timestamps force recompilation even in emulator builds
    # without generated header dependencies; structure layouts must agree.
    data=original.read_bytes().replace(b'\r\n',b'\n')
    (vendor/name).write_bytes(data)
    snapshot['files'][name]=hashlib.sha256(data).hexdigest()
snapshot['snapshot_date']=datetime.date.today().isoformat()
manifest.write_text(json.dumps(snapshot,indent=2)+'\n')
(root/'cu_esp_uzenet.c').touch()
print('Updated portable firmware and adapter dependency in',root)
