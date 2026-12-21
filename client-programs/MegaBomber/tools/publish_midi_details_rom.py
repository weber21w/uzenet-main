"""Publish only the validated MIDI support-balance ROM; no source or listening files."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,sqlite3,struct,sys,zlib
BUILD=12
DIGEST='d1695be92880b169420c28849784e617c160087b76887889bc235cc9fd5b8fbe'
PREVIOUS='df6b3a65a2e488ac8e1a12f8254df919231f1acfa084d554aabb867315496f27'
EX_DIGEST='c3a3dd1d7c9d01f54598d92b9b12d0177e2393261cb383a21dc125678bc1ede8'
RELEASE='megabomber-midi-details-20261215'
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
 assert old and old['id']==20 and old['published'] and ((old['build']==11 and old['sha256']==PREVIOUS)or(old['build']==BUILD and old['sha256']==DIGEST))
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
   'MegaBomber MIDI - All maps online','Resident network 12 / clearer supporting parts (2026-12-15)',
   'Clearer alternate-stage harmony and supporting details with the approved lead and bass preserved.',
   'Every console needs MIDI build 12. MIDI and EX rooms are separate. Copy only MGABMBER.UZE to SD; requires 128 KiB SPI RAM and the current UzeNet endpoint. '
   'Choose UZENET, confirm one local controller, then START in Ready. The first human selects rules/maps; any human advances trophies. Empty seats become CPUs and clients share their planning. '
   'Both alternate themes bring up the quieter harmony and supporting voice. The approved lead, bass, drums, instrument envelopes and pitch bends are unchanged. All 47 patches and the other nine music streams are preserved. Short trophy notes and faster result-screen timing are retained. '
   'After the title, map/menu/result transitions preserve the live session and write only changed flash pages. '
   'All 30 layouts passed. Complete alternate loops were recorded directly from 1,788,204 AVR audio-output writes with no clipping, and the music cache matches the ROM. Paired MAP2 measured 60 updates/s with shared three-victory progression. Native programs are byte-identical to build 11 except the compatibility build byte. The 29 arenas retain the qualified resident handoff method. Hardware, WAN latency and four-console runtime remain unqualified. Online pause, late joins and CPU replacement are disabled.',
   'MGABMBER.UZE',target.name,len(blob),DIGEST,'local-deploy')
 result={name:old[name]for name in('id','room_rom_id','title','build','sha256','published')}
 result['EX_unchanged']=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)['sha256']==EX_DIGEST
 assert result['EX_unchanged'];(base/'publication.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
if __name__=='__main__':main()
