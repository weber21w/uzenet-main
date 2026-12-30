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
esp_only={
    'src/un_feature_policy.c',
    'src/un_rx_filter.c',
    'src/un_rx_filter_at.c',
    'src/un_rx_path.c',
    'src/un_uart_path.c',
}
for folder in ('src','include'):
    for f in (source/folder).glob('*'):
        rel=str(f.relative_to(source))
        if f.suffix in ('.c','.h') and rel not in esp_only and rel in snapshot['files']:
            snapshot['files'][rel]=''
for extra in ('include/uzenet_coproc.h','include/uzenet_coproc_timing.h','src/uzenet_coproc.c','src/uzenet_coproc_cpu.c',
              'include/un_room_core.h','src/un_room_core.c',
              'include/un_mux_core.h','src/un_mux_core.c',
              'include/un_voice_core.h','src/un_voice_core.c',
              'include/un_boot6_host.h','src/un_boot6_host.c'):
    snapshot['files'].setdefault(extra,'')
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
