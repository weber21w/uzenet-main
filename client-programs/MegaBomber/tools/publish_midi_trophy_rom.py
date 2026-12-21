"""Publish only the validated MIDI trophy-ending ROM; no source or listening files."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,sqlite3,struct,sys,zlib
BUILD=10
DIGEST='c81151f008edda48fa6d62c1a7b7f14b41f2448fe9935eb9e0bb2ef7703a5856'
PREVIOUS='2bb201ce659ed49801343a3898f4ac1601bcf66d83b54c933b4af7de1aa99277'
EX_DIGEST='c3a3dd1d7c9d01f54598d92b9b12d0177e2393261cb383a21dc125678bc1ede8'
RELEASE='megabomber-midi-trophy-20261215'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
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
 assert old and old['id']==20 and old['published'] and ((old['build']==9 and old['sha256']==PREVIOUS)or(old['build']==BUILD and old['sha256']==DIGEST))
 assert ex and ex['id']==21 and ex['build']==7 and ex['sha256']==EX_DIGEST
 public=Path('/opt/uzenet/uzenet-site/downloads')/RELEASE
 if public.exists():assert sha(public/'MGABMBER.UZE')==DIGEST
 print(json.dumps({'preflight':'passed','build':BUILD,'sha256':DIGEST,'public_files':['MGABMBER.UZE']}),flush=True)
 if not args.publish:return
 backup=base/'accounts-before-publication.db'
 if not backup.exists():
  fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
  with sqlite3.connect(store.database_path)as db,sqlite3.connect(backup)as target:db.backup(target)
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
   'MegaBomber MIDI - All maps online','Resident network 10 / shorter trophy ending (2026-12-15)',
   'Shorter final trophy notes, native MIDI audio and 29 online arenas in one UZE.',
   'Every console needs MIDI build 10. MIDI and EX rooms are separate. Copy only MGABMBER.UZE to SD; requires 128 KiB SPI RAM and the current UzeNet endpoint. '
   'Choose UZENET, confirm one local controller, then START in Ready. The first human selects rules/maps; any human advances trophies. Empty seats become CPUs and clients share their planning. '
   'The final trophy tones now stop within three frames and the empty tail is removed; the cue ends at 2.55 seconds. The other ten music streams and all shared effects are unchanged. Faster result-screen timing is retained. '
   'After the title, map/menu/result transitions preserve the live session and write only changed flash pages. '
   'All 30 linked layouts and the updated music cache passed. Native AVR playback confirmed three-frame final notes; local and paired three-victory progression and hurry/draw cues passed. Paired MAP2 gameplay measured 60 updates/s. All 29 map handoffs were qualified in build 9, with the same resident loader and gameplay. Hardware, WAN latency and four-console runtime remain unqualified. Online pause, late joins and CPU replacement are disabled.',
   'MGABMBER.UZE',target.name,len(blob),DIGEST,'local-deploy')
 result={name:old[name]for name in('id','room_rom_id','title','build','sha256','published')}
 result['EX_unchanged']=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)['sha256']==EX_DIGEST
 assert result['EX_unchanged'];(base/'publication.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
if __name__=='__main__':main()
