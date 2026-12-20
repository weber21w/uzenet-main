"""Publish the validated lobby-wait/event-reset game build, retaining history."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-lobby-wait-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
blob=(r/'source/uzenet-master/client-programs/RCF1/default/RcProAm.uze').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',3)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==3
assert hashlib.sha256(blob).hexdigest()==checks['sha256']
assert checks['release_validators']==32 and checks['live_browser']
smoke=json.loads((r/'source/uzenet-master/client-programs/RCF1/build/network-avr/results.json').read_text())
assert smoke['passed'] and smoke['players']==4 and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==2 and old['sha256']=='cbc822980674a1f8f3fdf4588493086cce88c5410c54597df17ab0c69629dc19'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
digest=hashlib.sha256(blob).hexdigest();roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',3,'RCF1','2026-10-24 lobby waiting',old['description'],
  'UzeNet waits for the host to press START - OTHERS LATE JOIN; B BACK cancels. Connection/entry failures retry instead of ending the waiting screen. Empty seats use CPU cars, with later humans queued for intermission. Each new single race or Grand Prix clears upgrades, credits and scores for every car; starting wallets are 14 and 4 points respectively. Grand Prix progress carries only between its three races, and quitting clears it. Native, four-player AVR and live browser checks passed. Existing profile-8 firmware is sufficient; no module update. Physical hardware remains untested. Keep RCPROAM.UZE in the SD root; all players should use this build. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build3-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 3:',digest)
