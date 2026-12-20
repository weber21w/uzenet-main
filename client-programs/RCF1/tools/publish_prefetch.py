"""Publish sprite-background prefetch after measured frame-tail checks."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-prefetch-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
game=r/'source/uzenet-master/client-programs/RCF1'
blob=(game/'default/RcProAm.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',8)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==8 and checks['release_validators']==39 and checks['live_browser']
assert checks['sha256']==digest and checks['sram_bytes']==1752
smoke=json.loads((game/'build/network-four/results.json').read_text())
assert smoke['passed'] and smoke['players']==4 and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0 and smoke['map_read_checks']>0
tail=json.loads((game/'build/prefetch-stress/frame-times-0.json').read_text())
stress=json.loads((game/'build/prefetch-stress/results.json').read_text())
assert stress['passed'] and not stress['uart_overruns'] and min(stress['stack_gap'])>0 and stress['map_read_checks']>=1800
assert tail['update_gap_fields_max']<=2 and tail['update_gap_fields_p99']<=2 and tail['missed_fields']<=61
assert stress['sprite_pressure'][0]['deadline']<=3
natural=json.loads((game/'build/prefetch-natural/results.json').read_text())
assert natural['passed'] and not natural['uart_overruns'] and min(natural['stack_gap'])>0
assert natural['cadence'][0]['missed']<=2
pixels=json.loads((game/'build/compositor-avr/results.json').read_text())
assert pixels['passed'] and pixels['cases']==4352 and pixels['untouched_tile_canaries']
assert (r/'rcf1-build8-source.tar.gz').is_file()
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==7 and old['sha256']=='8b58152c53e10c32fc1d5de04a23e3b07db0f352f769f55c247501b8657b3726'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',8,'RCF1','2026-10-24 sprite-background prefetch',old['description'],
  'Prefetches sprite background tile IDs before copying flash tile pixels, using 32 existing scratch bytes and no additional persistent SRAM. Ordinary racing in a matching 511-field emulator sample improves from 59.5 to 59.8 updates/sec (four missed fields down to two); the cold-cache four-car moving-camera fixture improves from 50.1 to 52.8 (84 missed fields down to 61). Maximum update gaps remain two fields. Car art stays in flash. Program 61338 bytes, 102 free. All 39 release checks, 30000 background pixel-reference layouts, 4352 AVR sprite pixel-reference cases, map-cache comparisons, four-player AVR and live browser checks passed. Measurements are scenario-specific; physical hardware remains untested. Keep RCPROAM.UZE in the SD root; all players should update. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build8-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 8:',digest)
