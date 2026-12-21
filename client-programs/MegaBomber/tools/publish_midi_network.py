"""Run beside the accepted MIDI bundle on uzenet.us; preflight by default."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,sqlite3,struct,sys,zlib

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--publish',action='store_true');a=p.parse_args()
 base=Path(__file__).resolve().parent
 accepted=json.loads((base/'acceptance.json').read_text());report=json.loads((base/'build-report.json').read_text())
 blob=(base/'MGABMBER.UZE').read_bytes();digest=sha(base/'MGABMBER.UZE')
 assert accepted['passed'] and digest==accepted['package_sha256']==report['package_sha256']
 assert len(blob)==report['package_bytes']==2052608 and report['edition']=='midi'
 assert accepted['online_maps']==accepted['local_maps']==list(range(29))
 assert all(r['both_full_flash_CRCs_match']for r in accepted['sweep']['sweep'])
 assert all(r['full_image_matches']for r in accepted['local']['sweep'])
 for test in ('results','local'):
  rounds=accepted[test]['three_victory_match'];assert len(rounds)==3 and rounds[-1]['returned_to_setup']
 assert min(accepted['results']['gameplay_hz'])>=59
 assert accepted['stack']['stack_guard_bytes']==16 and all(not r['hit']for r in accepted['stack']['stack_watch'])
 for test in ('results','stack','sweep','local'):assert accepted[test]['rom_sha256']==digest
 assert blob[0x199]==2, 'MIDI must advertise the 128-KiB SPI RAM baseline'
 assert report['frontend_id']==29 and report['resident_prefix_bytes']==5120
 assert struct.unpack_from('<I',blob,405)[0]==len(blob)-61952
 records=[(0,0)]+[(i+1,(i+1)*61952)for i in range(29)]+[(30,report['arena0_sector']*512)]
 for i,at in records:
  n=struct.unpack_from('<I',blob,at+8)[0]
  assert blob[at:at+6]==b'UZEBOX' and 0<n<=61440
  assert zlib.crc32(blob[at+512:at+512+n])==struct.unpack_from('<I',blob,at+334)[0]
 assert b'MB4MIDI0'+bytes([7,0,0,0])in blob[61952+512:2*61952]
 for line in (base/'SHA256SUMS.txt').read_text().splitlines():
  expected,name=line.split('  ');assert sha(base/name)==expected
 sys.path.insert(0,'/opt/uzenet/uzenet-api')
 from account_store import AccountStore
 from app import UzeNetApplication
 UzeNetApplication._validate_uze_blob(blob)
 UzeNetApplication._validate_uzenet_release_identity(blob,'MB4MIDI0',7)
 store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
 old=store.get_official_rom_by_room_id('MB4MIDI0',include_unpublished=True)
 ex=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)
 previous='e9a2e78c7d8afb2b2ab0b0242c3616259fd6f5631a55b0426a32eebc58084e18'
 ex_digest='c3a3dd1d7c9d01f54598d92b9b12d0177e2393261cb383a21dc125678bc1ede8'
 assert old and old['id']==20 and old['published']
 assert (old['build']==3 and old['sha256']==previous)or(old['build']==7 and old['sha256']==digest),'MIDI catalog changed; rebase first'
 assert ex and ex['build']==7 and ex['sha256']==ex_digest,'EX catalog changed; inspect before publication'
 public=Path('/opt/uzenet/uzenet-site/downloads/megabomber-midi-online-20261215')
 files=['MGABMBER.UZE','README.txt','acceptance.json','build-report.json','source.tar.gz','SHA256SUMS.txt']
 if public.exists():
  for name in files:assert sha(public/name)==sha(base/name),'Existing download differs'
 print(json.dumps({'preflight':'passed','build':7,'sha256':digest,'url':'https://uzenet.us/downloads/megabomber-midi-online-20261215/MGABMBER.UZE'}),flush=True)
 if not a.publish:return
 backup=base/'accounts-before-publication.db'
 if not backup.exists():
  fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
  with sqlite3.connect(store.database_path)as db,sqlite3.connect(backup)as target:db.backup(target)
 if not public.exists():
  temp=public.with_name('.megabomber-midi-online-20261215-staging');temp.mkdir(exist_ok=True,mode=0o755)
  for name in files:shutil.copyfile(base/name,temp/name);(temp/name).chmod(0o644)
  os.replace(temp,public)
 if old['sha256']!=digest:
  roms=Path('/var/lib/uzenet/roms');target=roms/('megabomber-midi-'+digest+'.uze')
  if target.exists():assert sha(target)==digest
  else:
   with target.open('xb')as f:f.write(blob)
  owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid);target.chmod(0o640)
  with store.connect()as db:
   actors=db.execute('SELECT user_id FROM account_founders').fetchall();assert len(actors)==1
  old=store.update_official_rom(actors[0][0],20,'MB4MIDI0',7,
   'MegaBomber MIDI - All maps online','Resident network 7 (2026-12-15)',
   'All 29 MIDI arenas online, shared settings and trophy dismissal, distributed CPU planning, and resident partial flashing in one 128-KiB-SPI-RAM UZE.',
   'Every console needs this same MIDI build. MIDI and EX rooms are separate. Keep MGABMBER.UZE intact on SD; no separate data files. Requires 128 KiB SPI RAM and the current UzeNet endpoint. '
   'Choose UZENET, confirm one local controller, then START in the Ready lobby. Empty seats become CPUs; clients share their planning. The first human controls rules and maps; any human advances trophies. '
   'All 29 arenas share a menu/result overlay, preserving score and the live session through partial flashes without reset or full boot flashing after the title. Original audio and graphics remain intact. '
   'Paired AVR emulators verified all maps, three-victory results and approximately 60 updates/s locally; local mode and stack guards passed. Known BL5 FF8C/FFAA helpers are checked. Hardware, WAN and four-console runtime are unqualified. Online pause, late joins and CPU replacement are disabled.',
   'MGABMBER.UZE',target.name,len(blob),digest,'local-deploy')
 result={k:old[k]for k in ('id','room_rom_id','title','build','sha256','published')}
 result['EX_unchanged']=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)['sha256']==ex_digest
 assert result['EX_unchanged'];(base/'publication.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))

if __name__=='__main__':main()
