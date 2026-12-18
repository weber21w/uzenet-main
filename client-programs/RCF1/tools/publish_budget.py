"""Publish bounded sprite work and two starting upgrade points."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-budget-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
game=r/'source/uzenet-master/client-programs/RCF1'
blob=(game/'default/RcProAm.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',9)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==9 and checks['release_validators']==39 and checks['live_browser']
assert checks['sha256']==digest and checks['sram_bytes']==1752
smoke=json.loads((game/'build/network-repeat-final/results.json').read_text())
assert smoke['passed'] and smoke['players']==2 and smoke['same_session_second_race'] and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0 and smoke['map_read_checks']>0
tail=json.loads((game/'build/budget-stress/frame-times-0.json').read_text())
stress=json.loads((game/'build/budget-stress/results.json').read_text())
assert stress['passed'] and not stress['uart_overruns'] and min(stress['stack_gap'])>0 and stress['map_read_checks']>=1800
assert tail['update_gap_fields_max']<=2 and tail['update_gap_fields_p99']<=2 and tail['missed_fields']<61
natural=json.loads((game/'build/budget-natural/results.json').read_text())
assert natural['passed'] and not natural['uart_overruns'] and min(natural['stack_gap'])>0
assert natural['cadence'][0]['missed']<=2
pixels=json.loads((game/'build/compositor-avr/results.json').read_text())
assert pixels['passed'] and pixels['cases']==4352 and pixels['untouched_tile_canaries']
assert (r/'rcf1-build9-source.tar.gz').is_file()
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==8 and old['sha256']=='b554815688b58215f85b45a183d10b3012005466e18989b36f7d849fbc422640'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',9,'RCF1','2026-10-24 sprite budget and starting points',old['description'],
  'Stops non-local sprite blits earlier to reserve time for logic. The local car retains the original raster safety cutoff; complete sprites stay in slot order, and renderer tables finish coherently. This trades some additional sprite omissions for fewer missed gameplay fields. All cars start new single races and GPs with two upgrade points. GP rewards carry between rounds. UzeNet continues through analysis and event setup in the same session; A/START advances for the host, B leaves. All 39 release checks, AVR pixel-reference tests, a two-client same-session second race, map-cache and live-browser checks passed. Physical hardware remains untested. Keep RCPROAM.UZE in the SD root; all players should update. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build9-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 9:',digest)
