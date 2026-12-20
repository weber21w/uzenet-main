"""Publish bounded SPI/sprite work and staggered CPU steering decisions."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-spi-speed-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
game=r/'source/uzenet-master/client-programs/RCF1'
blob=(game/'default/RcProAm.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',7)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==7 and checks['release_validators']==38 and checks['live_browser']
assert checks['sha256']==digest and checks['sram_bytes']==1752
smoke=json.loads((game/'build/network-four/results.json').read_text())
assert smoke['passed'] and smoke['players']==4 and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0 and smoke['map_read_checks']>0
tail=json.loads((game/'build/speed-release/frame-times-0.json').read_text())
stress=json.loads((game/'build/speed-release/results.json').read_text())
assert stress['passed'] and not stress['uart_overruns'] and min(stress['stack_gap'])>0 and stress['map_read_checks']>=1708
assert tail['update_gap_fields_max']<=2 and tail['update_gap_fields_p99']<=2 and tail['missed_fields']<100
assert stress['sprite_pressure'][0]['deadline']<=2
pixels=json.loads((game/'build/compositor-avr/results.json').read_text())
assert pixels['passed'] and pixels['cases']==4352 and pixels['untouched_tile_canaries']
assert (r/'rcf1-build7-source.tar.gz').is_file()
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==6 and old['sha256']=='b930bd2f3b77bff1858a6671713f97481667a393d4513e08317a5bba639612ae'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',7,'RCF1','2026-10-24 SPI and compositor speed',old['description'],
  'Pipelines foreground SPI reads while retaining SPIF polling and the HSync safety gate. Removes redundant sprite blitter padding and decoder counter work; sprite RAM indices are found once per row. Initial CPU steering decisions are staggered while preserving reaction intervals and per-tick physics. In the same moving-camera stress fixture, missed display fields fell from 100 to 84 and gameplay updates rose from 48.3 to 50.1/sec; worst and 99th-percentile gaps remain about 33 ms. SRAM is unchanged and flash grows four bytes (136 bytes remain). Car art remains in flash. All 38 release checks, 4352 actual AVR sprite pixel-reference cases, 1708 map-cache comparisons, four-player AVR and live browser checks passed. Measurements are scenario-specific; physical hardware remains untested. Keep RCPROAM.UZE in the SD root; all players should update. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build7-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 7:',digest)
