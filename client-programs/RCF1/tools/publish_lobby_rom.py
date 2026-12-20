"""Publish the validated RCF1 build through the official catalog store."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-lobby-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
source=r/'source/uzenet-master/client-programs/RCF1/default/RcProAm.uze'
blob=source.read_bytes()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',1)
assert hashlib.sha256(Path('/usr/local/bin/uzenet-room-server').read_bytes()).hexdigest()==json.loads((r/'deployment.json').read_text())['/usr/local/bin/uzenet-room-server']
assert json.loads((r/'live-lobby.json').read_text())['passed']
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
assert not store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
 assert actor
digest=hashlib.sha256(blob).hexdigest();roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.create_official_rom(actor[0],'RCF1SNP2',1,'RCF1','2026-10-24 build 1',
  'Four-car racing with local play and 1-4 UzeNet humans, CPU-filled seats, three-race Grand Prix events and permanent upgrades. Requires 4 MiB SPI RAM. Keep RCPROAM.UZE in the SD root; all tracks and audio are bundled.',
  'One UZENET option; start alone with three CPUs. Late humans wait for all current humans to finish, then inherit a CPU car at the next setup, including upgrades, credits and points. Intermission shows six-character names; SELECT toggles race analysis. Host advances. Hardware requires profile-8 module firmware from /downloads/rcf1-lobby-1/; browser endpoint is updated. UART remains 57600 baud. Native 1-4-human and real TLS/UDP admission tests passed; two AVR emulators passed racing/intermission with zero UART overruns. Live browser solo start and late waiting verified. Active disconnect ends the match. Physical hardware is untested.',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 1: /api/roms/'+str(result['id'])+'/download; SHA256 '+digest)
