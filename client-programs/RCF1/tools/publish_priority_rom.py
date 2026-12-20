"""Publish car-priority rendering only after the performance and game checks."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-priority-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
blob=(r/'source/uzenet-master/client-programs/RCF1/default/RcProAm.uze').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',4)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==4 and checks['release_validators']==33 and checks['live_browser']
assert checks['sha256']==hashlib.sha256(blob).hexdigest()
assert checks['baseline_fps']==checks['new_fps']
smoke=json.loads((r/'source/uzenet-master/client-programs/RCF1/build/network-four/results.json').read_text())
assert smoke['passed'] and smoke['players']==4 and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==3 and old['sha256']=='968ba7ccc47b6e147c9a4cca1d08e2364f4428d260af31ea22b7988a775b1d98'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
digest=hashlib.sha256(blob).hexdigest();roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',4,'RCF1','2026-10-24 car sprite priority',old['description'],
  'Cars claim RAM tiles before position badges and effects in both priority phases. This prevents badges from evicting cars, reducing flicker during position changes. The shared 32-tile pool remains a limit with four visible cars; this is not a complete flicker-free renderer. Car artwork stays in flash; SRAM is unchanged and program size increases by 10 bytes. Four-visible-car emulator cadence was identical before and after: 55.77 FPS in the stress fixture. Native allocator regression, release, four-player AVR and live browser checks passed. Physical hardware remains untested. Keep RCPROAM.UZE in the SD root; all players should use this build. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build4-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 4:',digest)
