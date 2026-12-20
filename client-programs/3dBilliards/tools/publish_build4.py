#!/usr/bin/env python3
"""Publish the tested full-orbit attract-demo release to its existing catalog entry."""
import argparse,hashlib,json,os,shutil,stat,sys,tempfile
from pathlib import Path

def sha(data):return hashlib.sha256(data).hexdigest()
def atomic(path,data,mode=0o644,owner=None):
 fd,tmp=tempfile.mkstemp(prefix='.'+path.name+'.',dir=path.parent)
 try:
  with os.fdopen(fd,'wb')as f:
   os.fchmod(f.fileno(),mode)
   if owner:os.fchown(f.fileno(),*owner)
   f.write(data);f.flush();os.fsync(f.fileno())
  os.replace(tmp,path)
 finally:Path(tmp).unlink(missing_ok=True)

def main():
 p=argparse.ArgumentParser();p.add_argument('stage',type=Path);p.add_argument('--publish',action='store_true');a=p.parse_args()
 stage=a.stage.resolve();m=json.loads((stage/'manifest.json').read_text());public=stage/'public'
 assert(m['id'],m['room_rom_id'],m['build'],m['file_name'],m['directory'])==(45,'3DBILLRD',4,'3DBILLRD.UZE','3dbilliards-build4')
 assert m['sha256']=='6cc9f455862dc02c5c58b2deedc6d2264dbcf6879cb006d122905a901cf10bdd'
 blob=(public/m['file_name']).read_bytes();assert len(blob)==m['file_size']==61992 and sha(blob)==m['sha256']
 assert int.from_bytes(blob[8:12],'little')==61068 and blob[0x199]==2 and int.from_bytes(blob[0x195:0x199],'little')==40
 for name,h in m['files'].items():assert name==Path(name).name and sha((public/name).read_bytes())==h,name
 proof=json.loads((public/'validation.json').read_text());assert proof['rom_sha256']==m['sha256'] and proof['host_checks_passed'] and proof['crossplay_passed'] and proof['compat']=='0x9f9e1acd'
 for name in ['title-validation.json','mouse-validation.json','camera-validation.json']:
  check=json.loads((public/name).read_text());assert check['passed']and check['rom_sha256']==m['sha256']and check['state_writes']==0 and check['watch_hits']==0
 check=json.loads((public/'crossplay-validation.json').read_text());assert check['passed']and check['rom_sha256']==m['sha256']and check['state_writes']==0 and check['verified_server_tls']
 assert len(check['shots'])==6 and all(s['equal_ball_and_match_state']for s in check['shots'])
 assert check['peer_rom_sha256']=='91eae9364c044b90c8ce2c1d91c0f2e3721cf2d0eff66c3406d1fbc6be4d79c3'
 camera=json.loads((public/'camera-validation.json').read_text())
 assert camera['manual_views_seen']==list(range(64)) and camera['title_views_seen']==list(range(64))
 assert camera['camera_preserves_game_state'] and camera['shot_camera_freeze'] and camera['maximum_break_physics_hz']>=21.5
 title=json.loads((public/'title-validation.json').read_text())
 assert title['checks']['full_six_shot_rack_and_loop'] and title['checks']['clean_local_start_after_demo']
 sys.path.insert(0,'/opt/uzenet/uzenet-api')
 from account_store import AccountStore
 from app import UzeNetApplication
 UzeNetApplication._validate_uze_blob(blob);UzeNetApplication._validate_uzenet_release_identity(blob,'3DBILLRD',4)
 store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
 catalog=store.list_official_roms(include_unpublished=True)
 old=store.get_official_rom(45);original=store.get_official_rom(43);history=store.list_official_rom_releases(45)
 assert old['room_rom_id']=='3DBILLRD'and old['published']
 assert(old['build'],old['sha256'])in[(3,'f08a4427988406e98734743b76cc71fd49152f9aa390deaf3ea169b01b47e5d8'),(4,m['sha256'])]
 assert original['build']==8 and original['sha256']==check['peer_rom_sha256']
 assert max(r['build']for r in history)<=4
 with store.connect()as db:
  actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
  conflict=db.execute('SELECT id FROM official_roms WHERE lower(file_name)=lower(?)',(m['file_name'],)).fetchone();assert conflict and conflict[0]==45
 site=Path('/opt/uzenet/uzenet-site');page=site/'roms.html';html=page.read_bytes();text=html.decode();marker='  <section class="card pageCard" id="3dbilliards">'
 assert text.count(marker)==1;start=text.index(marker);end=text.index('  </section>',start)+len('  </section>\n')
 card=(stage/'card.html').read_text();assert m['sha256']in card and '/api/roms/45/download'in card
 target=site/'downloads'/m['directory'];assert not target.is_symlink()
 if target.exists():
  for name,h in m['files'].items():assert sha((target/name).read_bytes())==h
 if not a.publish:print(json.dumps(dict(ready=True,id=45,build=4,sha256=m['sha256'],file_size=len(blob),original_2d_preserved=original['sha256'])));return
 if not(stage/'catalog-before.json').exists():atomic(stage/'catalog-before.json',json.dumps(dict(current=old,original=original,releases=history),indent=2).encode(),0o600)
 if not(stage/'roms-before.html').exists():atomic(stage/'roms-before.html',html,0o600)
 if not target.exists():
  tmp=Path(tempfile.mkdtemp(prefix='.3dbilliards-build4-',dir=target.parent))
  try:
   for name in m['files']:shutil.copyfile(public/name,tmp/name);(tmp/name).chmod(0o644)
   tmp.chmod(0o755);os.rename(tmp,target)
  finally:
   if tmp.exists():shutil.rmtree(tmp)
 romdir=Path('/var/lib/uzenet/roms');rom=romdir/('3dbilliards-'+m['sha256']+'.uze');assert not rom.is_symlink()
 if not rom.exists():
  st=romdir.stat();atomic(rom,blob,0o640,(st.st_uid,st.st_gid))
 assert sha(rom.read_bytes())==m['sha256']and page.read_bytes()==html
 assert store.get_official_rom(45)==old,'Catalog changed while staging'
 result=old if old['build']==4 else store.update_official_rom(actor[0],45,'3DBILLRD',4,m['title'],m['version'],m['description'],m['release_notes'],m['file_name'],rom.name,len(blob),m['sha256'],'ssh-maintenance')
 assert result['published']and result['sha256']==m['sha256']
 assert page.read_bytes()==html,'Page changed during publication'
 st=page.stat();atomic(page,(text[:start]+card+text[end:]).encode(),stat.S_IMODE(st.st_mode),(st.st_uid,st.st_gid))
 updated=page.read_text();s=updated.index(marker);e=updated.index('  </section>',s)+len('  </section>\n')
 assert updated.count(marker)==1 and text[:start]+text[end:]==updated[:s]+updated[e:]
 assert store.get_official_rom(43)==original
 assert [r for r in store.list_official_roms(include_unpublished=True) if r['id']!=45]==[r for r in catalog if r['id']!=45]
 releases=store.list_official_rom_releases(45)
 assert all(any(r['build']==prior['build']and r['sha256']==prior['sha256']for r in releases)for prior in history)
 receipt=dict(published=True,id=45,build=4,sha256=m['sha256'],bytes=len(blob),source_commit=m['source_commit'],history_preserved=True,original_2d_unchanged=True,other_cards_unchanged=True,download='https://uzenet.us/api/roms/45/download',page='https://uzenet.us/roms.html#3dbilliards')
 atomic(stage/'published.json',json.dumps(receipt,indent=2).encode());print(json.dumps(receipt))
if __name__=='__main__':main()
