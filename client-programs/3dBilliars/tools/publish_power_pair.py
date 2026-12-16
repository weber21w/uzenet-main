#!/usr/bin/env python3
"""Publish the coordinated power-r1 billiards pair through the catalog store."""
import argparse,hashlib,json,os,shutil,stat,sys,tempfile,zlib
from pathlib import Path

def sha(data):return hashlib.sha256(data).hexdigest()
def atomic(path,data,mode=0o644,owner=None):
 fd,name=tempfile.mkstemp(prefix='.'+path.name+'.',dir=path.parent)
 try:
  with os.fdopen(fd,'wb') as f:
   os.fchmod(f.fileno(),mode)
   if owner:os.fchown(f.fileno(),*owner)
   f.write(data);f.flush();os.fsync(f.fileno())
  os.replace(name,path)
 finally:Path(name).unlink(missing_ok=True)

def replace_cards(text,entries,stage):
 for m in entries:
  marker='  <section class="card pageCard" id="'+m['anchor']+'">'
  assert text.count(marker)==1
  start=text.index(marker);end=text.index('  </section>',start)+len('  </section>\n')
  card=(stage/m['directory']/'card.html').read_text()
  assert m['sha256'] in card and f'/api/roms/{m["id"]}/download' in card
  text=text[:start]+card+text[end:]
 return text

def without_cards(text,entries):
 for m in entries:
  marker='  <section class="card pageCard" id="'+m['anchor']+'">'
  start=text.index(marker);end=text.index('  </section>',start)+len('  </section>\n')
  text=text[:start]+text[end:]
 return text

def main():
 p=argparse.ArgumentParser();p.add_argument('stage',type=Path);p.add_argument('--publish',action='store_true');a=p.parse_args()
 stage=a.stage.resolve();entries=json.loads((stage/'manifest.json').read_text())['entries']
 assert [(m['id'],m['room_rom_id'],m['build'])for m in entries]==[(43,'UZE8BALL',8),(45,'3DBILLRD',2)]
 sys.path.insert(0,'/opt/uzenet/uzenet-api')
 from account_store import AccountStore
 from app import UzeNetApplication
 store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
 before={r['id']:r for r in store.list_official_roms(include_unpublished=True)}
 histories={m['id']:store.list_official_rom_releases(m['id'])for m in entries}
 with store.connect() as db:
  actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone();assert actor
  for m in entries:
   row=db.execute('SELECT id FROM official_roms WHERE lower(file_name)=lower(?)',(m['file_name'],)).fetchone();assert row and row[0]==m['id']
 site=Path('/opt/uzenet/uzenet-site');page=site/'roms.html';html=page.read_bytes();new=replace_cards(html.decode(),entries,stage)
 assert without_cards(html.decode(),entries)==without_cards(new,entries)
 for m in entries:
  public=stage/m['directory']/'public';blob=(public/m['file_name']).read_bytes()
  assert len(blob)==m['file_size']==61992 and sha(blob)==m['sha256']
  UzeNetApplication._validate_uze_blob(blob)
  UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
  size=int.from_bytes(blob[8:12],'little');assert size==m['program_bytes'] and size<=61440
  assert blob[0x199]==2 and int.from_bytes(blob[0x195:0x199],'little')==40
  assert all(x==255 for x in blob[512+size:61952])
  for name,h in m['files'].items():assert Path(name).name==name and sha((public/name).read_bytes())==h,name
  proof=json.loads((public/'validation.json').read_text());assert proof['compat']=='0x9f9e1acd' and proof['crossplay']['passed'] and proof['crossplay']['mixed_renderers'] and proof['crossplay']['state_writes']==0
  assert proof['cartridges'][m['renderer']]['sha256']==m['sha256']
  match=json.loads((public/'crossplay-validation.json').read_text());assert match['passed'] and len(match['shots'])==6 and all(s['equal_ball_and_match_state']for s in match['shots'])
  assert match['shots'][0]['plan'][3]==250
  assert before[m['id']]['published'] and before[m['id']]['room_rom_id']==m['room_rom_id']
  assert (before[m['id']]['build'],before[m['id']]['sha256']) in [(m['previous_build'],m['previous_sha256']),(m['build'],m['sha256'])], 'Catalog changed'
  assert max(r['build']for r in histories[m['id']])<=m['build']
  target=site/'downloads'/m['directory'];assert not target.is_symlink()
  if target.exists():
   for name,h in m['files'].items():assert sha((target/name).read_bytes())==h
 if not a.publish:
  print(json.dumps({'ready':True,'entries':[{k:m[k]for k in ['id','build','sha256','file_size']}for m in entries],'unrelated_cards_preserved':True}));return
 if not(stage/'catalog-before.json').exists():atomic(stage/'catalog-before.json',json.dumps({'entries':before,'histories':histories},indent=2).encode(),0o600)
 if not(stage/'roms-before.html').exists():atomic(stage/'roms-before.html',html,0o600)
 # Install both verified payloads before changing either catalog entry.
 for m in entries:
  target=site/'downloads'/m['directory'];public=stage/m['directory']/'public'
  if not target.exists():
   tmp=Path(tempfile.mkdtemp(prefix='.'+m['directory']+'-',dir=target.parent))
   try:
    for name in m['files']:shutil.copyfile(public/name,tmp/name);(tmp/name).chmod(0o644)
    tmp.chmod(0o755);os.rename(tmp,target)
   finally:
    if tmp.exists():shutil.rmtree(tmp)
  romdir=Path('/var/lib/uzenet/roms');rom=romdir/(m['anchor']+'-'+m['sha256']+'.uze');assert not rom.is_symlink()
  if not rom.exists():
   st=romdir.stat();atomic(rom,(public/m['file_name']).read_bytes(),0o640,(st.st_uid,st.st_gid))
  assert sha(rom.read_bytes())==m['sha256']
 assert page.read_bytes()==html
 for m in entries:assert store.get_official_rom(m['id'])==before[m['id']], 'Catalog changed while staging'
 results=[]
 for m in entries:
  old=before[m['id']]
  if old['build']==m['build']:result=old
  else:result=store.update_official_rom(actor[0],m['id'],m['room_rom_id'],m['build'],m['title'],m['version'],m['description'],m['release_notes'],m['file_name'],m['anchor']+'-'+m['sha256']+'.uze',m['file_size'],m['sha256'],'ssh-maintenance')
  assert result['published']and result['sha256']==m['sha256']
  releases=store.list_official_rom_releases(m['id'])
  assert all(any(r['build']==prior['build']and r['sha256']==prior['sha256']for r in releases)for prior in histories[m['id']])
  results.append({k:m[k]for k in ['id','room_rom_id','build','title','sha256','file_size','source_commit']})
 assert page.read_bytes()==html
 st=page.stat();atomic(page,new.encode(),stat.S_IMODE(st.st_mode),(st.st_uid,st.st_gid))
 after={r['id']:r for r in store.list_official_roms(include_unpublished=True)}
 assert {k:v for k,v in before.items()if k not in [43,45]}=={k:v for k,v in after.items()if k not in [43,45]}
 receipt={'published':True,'entries':results,'history_preserved':True,'unrelated_catalog_and_cards_unchanged':True}
 atomic(stage/'published.json',json.dumps(receipt,indent=2).encode());print(json.dumps(receipt))
if __name__=='__main__':main()
