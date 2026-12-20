"""Publish the camera-cache release after measured tail-latency improvements."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-frame-tail-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
game=r/'source/uzenet-master/client-programs/RCF1'
blob=(game/'default/RcProAm.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',6)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==6 and checks['release_validators']==35 and checks['live_browser']
assert checks['sha256']==digest and checks['sram_bytes']==1752
smoke=json.loads((game/'build/network-four/results.json').read_text())
assert smoke['passed'] and smoke['players']==4 and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0
tail=json.loads((game/'build/worst-release/frame-times-0.json').read_text())
stress=json.loads((game/'build/worst-release/results.json').read_text())
assert stress['passed'] and not stress['uart_overruns'] and min(stress['stack_gap'])>0
assert tail['update_gap_fields_max']<checks['baseline_max_gap']
assert tail['update_gap_fields_p99']<checks['baseline_p99_gap']
assert tail['missed_fields']<checks['baseline_missed_fields']
assert stress['sprite_pressure'][0]['deadline']<checks['baseline_deadline_hits']
assert (r/'rcf1-build6-source.tar.gz').is_file()
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==5 and old['sha256']=='4bc5316fc28e4db121e3657f4af8e777070a191ebfee14b583f32c068f23e70a'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',6,'RCF1','2026-10-24 camera timing spikes',old['description'],
  'Targets slow frames at camera tile boundaries. Full row-head refreshes read 50 bytes instead of 98; a one-tile vertical scroll reuses the cache and fetches only two bytes. In the four-car moving-camera stress fixture, worst and 99th-percentile update gaps fell from three display fields to two (about 50 to 33 ms). Missed fields fell from 157 to 100 out of 511, and preparation deadline hits from 33 to 2. SRAM use and raster timing are unchanged; car artwork stays in flash. All 35 release checks, four-player AVR and live browser checks passed. These measurements are scenario-specific; physical hardware remains untested. Keep RCPROAM.UZE in the SD root; all players should use this build. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build6-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 6:',digest)
