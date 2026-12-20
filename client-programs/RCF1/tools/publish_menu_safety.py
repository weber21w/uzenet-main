"""Publish deliberate Continue/Quit and Back/Quit controls."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-menu-safety-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
game=r/'source/uzenet-master/client-programs/RCF1'
blob=(game/'default/RcProAm.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',10)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==10 and checks['release_validators']==39 and checks['live_browser']
assert checks['sha256']==digest and checks['sram_bytes']==1752
smoke=json.loads((game/'build/menu-network/results.json').read_text())
assert smoke['passed'] and smoke['players']==2 and smoke['same_session_second_race'] and smoke['menu_safety'] and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0 and smoke['map_read_checks']>0
tail=json.loads((game/'build/menu-stress/frame-times-0.json').read_text())
stress=json.loads((game/'build/menu-stress/results.json').read_text())
assert stress['passed'] and not stress['uart_overruns'] and min(stress['stack_gap'])>0 and stress['map_read_checks']>=1800
assert tail['update_gap_fields_max']<=2 and tail['update_gap_fields_p99']<=2 and tail['missed_fields']<61
assert (r/'rcf1-build10-source.tar.gz').is_file()
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==9 and old['sha256']=='2ca140bdf7fa81b5ee66b4669c5464d5082d3def9e3f0141b500813ac1fb66b9'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',10,'RCF1','2026-10-24 deliberate quit menus',old['description'],
  'START during racing opens Back/Quit with Back selected. A/START confirms the cursor choice; B always resumes, including when Quit is highlighted. From race analysis, A/START/B opens Continue/Quit with Continue selected; B cancels to results. Quitting requires moving the cursor and confirming. Continue retains the UzeNet session and advances to the next GP round or event setup. Network intermission service continues while choices are open, and incoming GP configuration preserves earned state. Two starting upgrade points and the sprite budget are unchanged. All 39 release checks, actual AVR menu cancellation and same-session second-race tests, scanline timing, and live-browser confirmed-quit checks passed. Physical hardware remains untested. Keep RCPROAM.UZE in the SD root and update all players. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build10-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 10:',digest)
