#!/usr/bin/env python3
"""Publish the tested 3D visual variant as a separate maintenance catalog entry."""
import argparse,hashlib,json,os,shutil,stat,sys,tempfile,zlib
from pathlib import Path

def sha(data):return hashlib.sha256(data).hexdigest()
def atomic(path,data,mode=0o644,owner=None):
 fd,tmp=tempfile.mkstemp(prefix='.'+path.name+'.',dir=path.parent)
 try:
  with os.fdopen(fd,'wb') as f:
   os.fchmod(f.fileno(),mode)
   if owner:os.fchown(f.fileno(),*owner)
   f.write(data);f.flush();os.fsync(f.fileno())
  os.replace(tmp,path)
 finally:Path(tmp).unlink(missing_ok=True)

def main():
 p=argparse.ArgumentParser();p.add_argument('stage',type=Path);p.add_argument('--publish',action='store_true');a=p.parse_args()
 stage=a.stage.resolve();m=json.loads((stage/'manifest.json').read_text());public=stage/'public'
 assert (m['room_rom_id'],m['matchmaking_room'],m['build'],m['title'],m['file_name'],m['directory'])==('3DBILLRD','UZE8BALL',1,'3dBilliards','3DBILLRD.UZE','3dbilliards-build1')
 assert m['sha256']=='ff0869f7102fa303cbad07b1cdf30958263ba1e6c1729b82585c7a44087a6e24'
 for name,h in m['files'].items():assert name==Path(name).name and sha((public/name).read_bytes())==h,name
 blob=(public/m['file_name']).read_bytes();assert sha(blob)==m['sha256'] and len(blob)==m['file_size']==61992
 size=int.from_bytes(blob[8:12],'little');assert size==60636 and zlib.crc32(blob[512:512+size])==int.from_bytes(blob[334:338],'little')
 assert blob[0x199]==2 and int.from_bytes(blob[0x195:0x199],'little')==40
 assert all(b==255 for b in blob[512+size:61952])
 proof=json.loads((public/'crossplay-validation.json').read_text());assert proof['passed']and proof['server']=='private-local-tls'and proof['rom_sha256']==m['sha256']and proof['state_writes']==0
 assert len(proof['shots'])==11 and all(s['equal_ball_and_match_state']for s in proof['shots'])
 for name in ('title-validation.json','mouse-validation.json'):
  proof=json.loads((public/name).read_text());assert proof['passed']and proof['rom_sha256']==m['sha256']and proof['watch_hits']==0 and proof['state_writes']==0
 sys.path.insert(0,'/opt/uzenet/uzenet-api')
 from account_store import AccountStore
 from app import UzeNetApplication
 UzeNetApplication._validate_uze_blob(blob)
 # This tested legacy cartridge has no updater identity marker. Catalog ID
 # 3DBILLRD is deliberately separate from shared runtime matchmaking UZE8BALL.
 marker=UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],1)
 store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
 before=store.list_official_roms(include_unpublished=True)
 old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
 original=store.get_official_rom(43);history=store.list_official_rom_releases(43)
 assert original and original['room_rom_id']=='UZE8BALL'and original['build']==7 and original['sha256']=='c2fb19be293d0c82d66b517da43c3e8db8c3a44a949c297340d863cf863b9bac'
 assert not old or (old['title']==m['title']and old['build']==1 and old['sha256']==m['sha256'])
 assert not any(r['title'].casefold()=='3dbilliards'and r['room_rom_id']!='3DBILLRD' for r in before)
 with store.connect() as db:
  actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
  collision=db.execute('SELECT room_rom_id FROM official_roms WHERE lower(file_name)=lower(?)',(m['file_name'],)).fetchone();assert not collision or collision[0]=='3DBILLRD'
 site=Path('/opt/uzenet/uzenet-site');page=site/'roms.html';html=page.read_bytes();text=html.decode();anchor=' <main class="narrow wide">\n';assert text.count(anchor)==1
 assert not old or text.count('id="3dbilliards"')<=1
 assert old or 'id="3dbilliards"'not in text
 target=site/'downloads'/m['directory'];assert not target.is_symlink()
 if target.exists():
  for name,h in m['files'].items():assert sha((target/name).read_bytes())==h
 if not a.publish:
  print(json.dumps(dict(ready=True,title=m['title'],catalog_id=m['room_rom_id'],matchmaking_room=m['matchmaking_room'],new_entry=not bool(old),sha256=m['sha256'],bytes=len(blob),legacy_rom_identity=not marker,original_preserved=original['sha256'])));return
 if not (stage/'catalog-before.json').exists():atomic(stage/'catalog-before.json',json.dumps(dict(entries=before,original=original,history=history),indent=2).encode(),0o600)
 if not (stage/'roms-before.html').exists():atomic(stage/'roms-before.html',html,0o600)
 if not target.exists():
  tmp=Path(tempfile.mkdtemp(prefix='.3dbilliards-build1-',dir=target.parent))
  try:
   for name in m['files']:
    shutil.copyfile(public/name,tmp/name);(tmp/name).chmod(0o644)
   tmp.chmod(0o755);os.rename(tmp,target)
  finally:
   if tmp.exists():shutil.rmtree(tmp)
 romdir=Path('/var/lib/uzenet/roms');rom=romdir/('3dbilliards-'+m['sha256']+'.uze')
 assert not rom.is_symlink()
 if not rom.exists():
  owner=romdir.stat();atomic(rom,blob,0o640,(owner.st_uid,owner.st_gid))
 assert sha(rom.read_bytes())==m['sha256'] and page.read_bytes()==html
 assert store.get_official_rom_by_room_id('3DBILLRD',include_unpublished=True)==old
 result=old or store.create_official_rom(actor[0],m['room_rom_id'],1,m['title'],m['version'],m['description'],m['release_notes'],m['file_name'],rom.name,len(blob),m['sha256'],'ssh-maintenance')
 assert result['published']and result['sha256']==m['sha256']
 card=(stage/'card.html').read_text().replace('@ROM_ID@',str(result['id']));assert f'/api/roms/{result["id"]}/download'in card
 assert page.read_bytes()==html
 if 'id="3dbilliards"'not in text:
  new=text.replace(anchor,anchor+card,1);st=page.stat();atomic(page,new.encode(),stat.S_IMODE(st.st_mode),(st.st_uid,st.st_gid))
 else:
  start=text.index('  <section class="card pageCard" id="3dbilliards">');end=text.index('  </section>',start)+len('  </section>\n');assert text[start:end]==card
 updated=page.read_text();assert updated.count('id="3dbilliards"')==1
 assert updated.replace(card,'',1)==text.replace(card,'',1),'An unrelated download card changed'
 assert store.get_official_rom(43)==original and store.list_official_rom_releases(43)==history
 after=store.list_official_roms(include_unpublished=True)
 assert [r for r in after if r['room_rom_id']!='3DBILLRD']==[r for r in before if r['room_rom_id']!='3DBILLRD'],'Unrelated catalog entries changed'
 assert any(r['build']==1 and r['sha256']==m['sha256']for r in store.list_official_rom_releases(result['id']))
 record=dict(published=True,title=m['title'],id=result['id'],catalog_id=m['room_rom_id'],matchmaking_room=m['matchmaking_room'],build=1,sha256=m['sha256'],bytes=len(blob),source_commit=m['source_commit'],original_catalog_unchanged=True,other_cards_unchanged=True,download=f'https://uzenet.us/api/roms/{result["id"]}/download',page='https://uzenet.us/roms.html#3dbilliards',static_download='https://uzenet.us/downloads/3dbilliards-build1/3DBILLRD.UZE')
 atomic(stage/'published.json',json.dumps(record,indent=2).encode());print(json.dumps(record))
if __name__=='__main__':main()
