"""Publish the one-scanline boot progress raster."""
from pathlib import Path
import hashlib,json,os,sys
r=Path('/home/ubuntu/releases/rcf1-load-progress-20261024')
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
game=r/'source/uzenet-master/client-programs/RCF1'
blob=(game/'default/RcProAm.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'RCF1SNP2',11)
checks=json.loads((r/'verification.json').read_text())
assert checks['passed'] and checks['build']==11 and checks['release_validators']==40 and checks['live_browser']
assert checks['sha256']==digest and checks['sram_bytes']==1752
smoke=json.loads((game/'build/load-network/results.json').read_text())
assert smoke['passed'] and smoke['players']==2 and smoke['same_session_second_race'] and smoke['menu_safety'] and not smoke['uart_overruns'] and min(smoke['stack_gap'])>0 and smoke['map_read_checks']>0
tail=json.loads((game/'build/load-stress/frame-times-0.json').read_text())
stress=json.loads((game/'build/load-stress/results.json').read_text())
assert stress['passed'] and not stress['uart_overruns'] and min(stress['stack_gap'])>0 and stress['map_read_checks']>=1800
assert tail['update_gap_fields_max']<=2 and tail['update_gap_fields_p99']<=2 and tail['missed_fields']<61
loading=json.loads((game/'build/loading-avr/results.json').read_text())
assert loading['passed'] and loading['full_height_sd_init'] and loading['one_loading_line']
assert loading['white_then_red'] and loading['screen_pixel_check'] and loading['title_restored'] and loading['stack_gap']>0
assert (r/'rcf1-build11-source.tar.gz').is_file()
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('RCF1SNP2',include_unpublished=True)
assert old['build']==10 and old['sha256']=='3183bf4e7d3a18afa2bd0b06073cd4017ec4c9337adbe082c2ce1d4f2864edc0'
(r/'previous-rom.json').write_text(json.dumps(old,indent=2)+'\n')
with store.connect() as db:
 actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
roms=Path('/var/lib/uzenet/roms');target=roms/('rcf1-'+digest+'.uze')
with target.open('xb') as f:f.write(blob)
target.chmod(0o640);os.chown(target,roms.stat().st_uid,roms.stat().st_gid)
try:
 result=store.update_official_rom(actor[0],old['id'],'RCF1SNP2',11,'RCF1','2026-10-24 one-line loading progress',old['description'],
  'Adds a single centered loading scanline after BL5-compatible full-height SD initialization and FAT mount. A white baseline is progressively covered in red according to copied asset sectors. Normal height returns before the title screen and emulator loading-speed hints remain enabled. The raster uses spare compositor scratch, never accesses SPI and adds no persistent SRAM. Unused legacy diagnostic helpers are excluded from this build to retain flash fit. All 40 release checks, native loading pixels/progress/sync/stack checks, two-client same-session menu/race tests and live-browser checks passed. Physical hardware remains untested. Keep RCPROAM.UZE in the SD root and update all players. Source: https://uzenet.us/downloads/rcf1-lobby-1/rcf1-build11-source.tar.gz',
  'RCPROAM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 target.unlink();raise
(r/'published-rom.json').write_text(json.dumps(result,indent=2)+'\n')
print('Published RCF1 build 11:',digest)
