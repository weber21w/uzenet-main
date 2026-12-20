"""Publish the tested RCF1 GP synchronization and title cursor release."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-gp-sync-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
game=r/'source/uzenet-master/client-programs/RCF1'
blob=(game/'default/RcProAm.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',12)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==12 and checks['release_validators']==41 and checks['live_browser']
assert checks['firmware_checks'] and checks['firmware_sanitizers'] and (r/'web-deployed.json').is_file()
assert checks['sha256']==digest and checks['sram_bytes']==1752
smoke=json.loads((game/'build/gp-network/results.json').read_text())
assert smoke['gp']
assert smoke['passed'] and smoke['players']==2 and smoke['same_session_second_race'] and smoke['menu_safety'] and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0 and smoke['map_read_checks']>0
tail=json.loads((game/'build/gp-stress/frame-times-0.json').read_text())
stress=json.loads((game/'build/gp-stress/results.json').read_text())
assert stress['passed'] and not stress['uart_overruns'] and min(stress['stack_gap'])>0 and stress['map_read_checks']>=1800
assert tail['update_gap_fields_max']<=2 and tail['update_gap_fields_p99']<=2 and tail['missed_fields']<61
loading=json.loads((game/'build/loading-avr/results.json').read_text())
assert loading['passed'] and loading['full_height_sd_init'] and loading['one_loading_line']
assert loading['white_then_red'] and loading['screen_pixel_check'] and loading['title_restored'] and loading['stack_gap']>0
assert (r/'rcf1-build12-source.tar.gz').is_file()
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==11 and old['sha256']=='5bf49430735a11c74b799ad69ec9a44201cce1209d132f0d2852709b11b130e6'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',12,'RCF1','2026-10-24 GP synchronization and title cursor',old['description'],
  'Moves the title cursor with two tile writes, avoiding full title redraw. Guests show WAITING FOR HOST. Matching shared module firmware retains future-round snapshot packets until the Room roster catches up, preventing lost GP configuration. Browser and both physical-module firmware bundles include this fix. All 41 release checks, shared firmware compatibility and sanitizer checks, two-client GP continuation, loading display and worst-case frame checks passed; live browser GP purchases and race start passed. Physical hardware remains untested. Update all players and physical modules. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build12-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 12:',digest)
