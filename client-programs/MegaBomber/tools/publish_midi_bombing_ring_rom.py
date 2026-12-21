"""Publish only the validated MIDI matched-bell/natural-ring ROM; no source or listening files."""
from pathlib import Path
import argparse,gzip,hashlib,json,os,shutil,sqlite3,struct,sys,zlib
BUILD=22
DIGEST='719157ed5c5212f93f3ca1e99c94887e368df01307f18c559e98796c59755d49'
PREVIOUS='3a75c928ff941e447860328ec059794538792a47a3690b44ed60a3217d9d2af6'
EX_DIGEST='c3a3dd1d7c9d01f54598d92b9b12d0177e2393261cb383a21dc125678bc1ede8'
RELEASE='megabomber-midi-bombing-ring-20261215'
def sha(p):
 digest=hashlib.sha256()
 with p.open('rb')as source:
  while chunk:=source.read(1024*1024):digest.update(chunk)
 return digest.hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--publish',action='store_true');args=p.parse_args()
 base=Path(__file__).resolve().parent;rom=base/'MGABMBER.UZE';blob=rom.read_bytes()
 assert len(blob)==2052608 and sha(rom)==DIGEST
 assert blob[0x199]==2 and struct.unpack_from('<I',blob,405)[0]==len(blob)-61952
 for at in [0]+[(i+1)*61952 for i in range(29)]+[3858*512]:
  size=struct.unpack_from('<I',blob,at+8)[0]
  assert blob[at:at+6]==b'UZEBOX' and 0<size<=61440
  assert zlib.crc32(blob[at+512:at+512+size])==struct.unpack_from('<I',blob,at+334)[0]
 assert b'MB4MIDI0'+bytes([BUILD,0,0,0])in blob[61952+512:2*61952]
 sys.path.insert(0,'/opt/uzenet/uzenet-api')
 from account_store import AccountStore
 from app import UzeNetApplication
 UzeNetApplication._validate_uze_blob(blob);UzeNetApplication._validate_uzenet_release_identity(blob,'MB4MIDI0',BUILD)
 store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
 old=store.get_official_rom_by_room_id('MB4MIDI0',include_unpublished=True);ex=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)
 assert old and old['id']==20 and old['published'] and ((old['build']==21 and old['sha256']==PREVIOUS)or(old['build']==BUILD and old['sha256']==DIGEST))
 assert ex and ex['id']==21 and ex['build']==7 and ex['sha256']==EX_DIGEST
 public=Path('/opt/uzenet/uzenet-site/downloads')/RELEASE
 if public.exists():assert sha(public/'MGABMBER.UZE')==DIGEST
 print(json.dumps({'preflight':'passed','build':BUILD,'sha256':DIGEST,'public_files':['MGABMBER.UZE']}),flush=True)
 if not args.publish:return
 backup=base/'accounts-before-publication.db.gz'
 if not backup.exists():
  assert shutil.disk_usage(base).free > Path(store.database_path).stat().st_size*1.25+64*1024*1024, 'insufficient room for verified private backup'
  raw_backup=base/'accounts-before-publication.db.part';packed=base/'accounts-before-publication.db.gz.part'
  assert not raw_backup.exists() and not packed.exists()
  for path in(raw_backup,packed):
   fd=os.open(path,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
  with sqlite3.connect(store.database_path)as db,sqlite3.connect(raw_backup)as target:db.backup(target)
  with raw_backup.open('rb')as src,gzip.open(packed,'wb',compresslevel=1)as dst:shutil.copyfileobj(src,dst,1024*1024)
  digest=hashlib.sha256()
  with gzip.open(packed,'rb')as src:
   while chunk:=src.read(1024*1024):digest.update(chunk)
  assert digest.hexdigest()==sha(raw_backup)
  os.replace(packed,backup);raw_backup.unlink()
 if not public.exists():
  temporary=public.with_name('.'+RELEASE+'-rom-staging');temporary.mkdir(exist_ok=True,mode=0o755)
  shutil.copyfile(rom,temporary/'MGABMBER.UZE');(temporary/'MGABMBER.UZE').chmod(0o644);os.replace(temporary,public)
 if old['sha256']!=DIGEST:
  roms=Path('/var/lib/uzenet/roms');target=roms/('megabomber-midi-'+DIGEST+'.uze')
  if target.exists():assert sha(target)==DIGEST
  else:
   with target.open('xb')as f:f.write(blob)
  owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid);target.chmod(0o640)
  with store.connect()as db:founders=db.execute('SELECT user_id FROM account_founders').fetchall();assert len(founders)==1
  old=store.update_official_rom(founders[0][0],20,'MB4MIDI0',BUILD,
   'MegaBomber MIDI - All maps online','Resident network 22 / matched bell tone and natural ring (2026-12-15)',
   'Opening notes use the accepted late bell tone and finish their natural ringing decay in both Bombing Melee tempos.',
   'Every console needs MIDI build 22. MIDI and EX rooms are separate. Copy only MGABMBER.UZE to SD; requires 128 KiB SPI RAM and the current UzeNet endpoint. '
   'Choose UZENET, confirm one local controller, then START in Ready. The first human selects rules/maps; any human advances trophies. Empty seats become CPUs and clients share their planning. '
   'Opening high notes now use the same wave as the accepted late Bell Entrance. Early key-offs that muted them around 0.37 seconds have been removed, letting the existing envelope ring for about 1.4 seconds. The accepted late passage, main melody, bass, percussion, Extreme Chaos and short trophy cue retain their settings. Initial track resets remain intact. This saves 80 music bytes and adds no firmware logic, RAM or wave pages. '
   'Lossless note packing fits the fuller arrangement into the existing music cache. All maps and assets remain inside this one .uze. Map/menu/result transitions preserve the live session and write only changed flash pages. '
   'All 30 layouts passed. A fresh paired emulator check measured 60 updates/s on both clients. Three shared trophies and the tightest map stack guard were qualified on build 19; the audio player and network logic are unchanged and SRAM layouts are identical. Complete normal and fast tracks were recorded from the native AVR player without clipping, and both Extreme Chaos recordings match build 21 exactly. The earlier full 29-map runtime qualification is retained. Physical hardware, WAN latency and four-console runtime remain unqualified. Online pause, late joins and CPU replacement are disabled.',
   'MGABMBER.UZE',target.name,len(blob),DIGEST,'local-deploy')
 result={name:old[name]for name in('id','room_rom_id','title','build','sha256','published')}
 result['EX_unchanged']=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)['sha256']==EX_DIGEST
 assert result['EX_unchanged'];(base/'publication.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
if __name__=='__main__':main()
