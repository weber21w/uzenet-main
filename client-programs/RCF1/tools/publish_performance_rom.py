"""Publish only the validated game build; module and services stay in place."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-performance-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
blob=(r/'source/uzenet-master/client-programs/RCF1/default/RcProAm.uze').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',2)
checks=json.loads((r/'performance-verification.json').read_text());assert checks['passed']
assert checks['build']==2 and hashlib.sha256(blob).hexdigest()==checks['sha256']
smoke=json.loads((r/'source/uzenet-master/client-programs/RCF1/build/final-four-smoke.json').read_text())
assert smoke['passed'] and smoke['players']==4 and smoke['uart_overruns']==0 and min(smoke['stack_gap'])>0
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==1 and old['sha256']=='640947054a3fe4f8efd966e11c7f41f7b3c52eca6a2d60faed3d7a6d9212460e'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
digest=hashlib.sha256(blob).hexdigest();roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',2,'RCF1','2026-10-24 performance',old['description'],
  'Client-authoritative position snapshots; no GGPO rollback or resimulation. Reduced redundant UART work, batched route reads, removed duplicate wall probes and bounded motion arithmetic to 16 bits. Speed HUD refreshes at 15 Hz; car physics remains at a nominal 60 Hz. All 896000 physics comparisons were byte-exact across 14 tracks. Emulator cadence improves most with three CPUs, but 60 FPS is not guaranteed. Native and AVR multiplayer/intermission checks passed, with no measured UART overruns or missed preparations. Existing profile-8 firmware is sufficient; no new module update. Physical hardware remains untested. Keep RCPROAM.UZE in the SD root; all players should use this build. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build2-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 2:',digest)
