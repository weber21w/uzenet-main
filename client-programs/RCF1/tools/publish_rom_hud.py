"""Publish the reviewed ROM HUD release after its game and performance checks."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-rom-hud-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
game=r/'source/uzenet-master/client-programs/RCF1'
blob=(game/'default/RcProAm.uze').read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',5)
digest=hashlib.sha256(blob).hexdigest()
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==5 and checks['release_validators']==34 and checks['live_browser']
assert checks['sha256']==digest and checks['hud_compositor_tiles']==0 and checks['sram_bytes']==1752
smoke=json.loads((game/'build/network-four/results.json').read_text())
assert smoke['passed'] and smoke['players']==4 and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0
pressure=json.loads((game/'build/network-pressure-verified/results.json').read_text())
assert pressure['passed'] and not pressure['uart_overruns'] and min(pressure['stack_gap'])>0
assert pressure['cadence'][0]['fps']>=checks['baseline_fps']
assert (r/'rcf1-build5-source.tar.gz').is_file()
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==4 and old['sha256']=='93f517eeb17e992e422c958a5d3374970e59faae44677c7baa92dbedf0fcf402'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',5,'RCF1','2026-10-24 ROM HUD',old['description'],
  'The permanent race HUD, including changing digits, renders from a compact one-bit ROM font and uses zero compositor tiles. This frees 12 of the 32 RAM tiles for cars and effects. Car artwork remains in flash and SRAM use is unchanged. Safe reuse of early VSync preparation windows avoids a frame-rate regression: the four-visible-car stress fixture measured about 56 gameplay updates/sec. Four unaligned cars can still exceed the 32-tile pool, so some multiplexing remains. All 34 release checks, four-player AVR and live browser tests passed. Physical hardware remains untested. Keep RCPROAM.UZE in the SD root; all players should use this build. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build5-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 5:',digest)
