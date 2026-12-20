"""Publish an exact verified Contra release over the existing maintenance SSH.

Run on uzenet.us: python3 publish_release.py STAGE [--publish].
Preflight is read-only; publication updates this title and its download card.
"""
import argparse,hashlib,json,os,re,shutil,sys,tempfile
from pathlib import Path
def sha(data):return hashlib.sha256(data).hexdigest()
def atomic(path,data,mode=0o644):
    fd,tmp=tempfile.mkstemp(prefix='.'+path.name,dir=path.parent)
    try:
        with os.fdopen(fd,'wb') as f:os.fchmod(f.fileno(),mode);f.write(data);f.flush();os.fsync(f.fileno())
        os.replace(tmp,path)
    finally:Path(tmp).unlink(missing_ok=True)
def main():
    p=argparse.ArgumentParser();p.add_argument('stage',type=Path);p.add_argument('--publish',action='store_true');a=p.parse_args()
    stage=a.stage.resolve();m=json.loads((stage/'manifest.json').read_text());public=stage/'public'
    assert m['room_rom_id']=='CONTRA01' and m['build']==5 and m['file_name']=='CONTRA.UZE'
    assert m['directory']==f'contra-build{m["build"]}'
    for name,digest in m['files'].items():
        assert Path(name).name==name and sha((public/name).read_bytes())==digest,name
    blob=(public/m['file_name']).read_bytes();assert len(blob)==m['file_size'] and sha(blob)==m['sha256']
    v=json.loads((public/'validation.json').read_text())
    assert v['uze_sha256']==m['sha256'] and v['package_verified'] and v['source_reproduction']['passed']
    assert v['source_reproduction']['uze_sha256']==m['sha256']
    assert v['network']['passed'] and v['network']['full_jungle_clear'] and v['network']['matched_game_steps']>=3456
    level=v['build']['level_first_sha256'];assert sha(blob[61952:2*61952]+blob[61952:])==level
    assert v['network']['uze_sha256']==v['desync']['uze_sha256']==m['sha256']
    assert v['local_avr']['uze_sha256']==v['raster']['uze_sha256']==v['projectiles']['uze_sha256']==level
    assert not any(v['local_avr'][k] for k in ('audio_underruns','pcm_underruns','video_misses'))
    for report in (v['desync'],v['projectiles']):assert report['passed']
    assert all(v['desync']['desync_detected']) and all(v['desync']['returned_to_menu'])
    assert all(not any(client[k] for k in ('audio_underruns','pcm_underruns','video_misses')) for client in v['network']['timing'])
    sys.path.insert(0,'/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from app import UzeNetApplication
    UzeNetApplication._validate_uze_blob(blob)
    assert UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
    store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
    with store.connect() as db:
        actor=db.execute('SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name=?',('D3thAdd3r',)).fetchone()
        assert actor
    old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    previous=m['supersedes']
    assert previous==dict(id=50,build=4,sha256='c041b9bbffd3097ef44f56968ca0c095aa3df0c6b9c3ca75fef6977b801dcf7b')
    assert old and old['id']==previous['id'] and old['published']
    same=old['sha256']==m['sha256'] and old['build']==m['build']
    assert same or (old['sha256']==previous['sha256'] and old['build']==previous['build']), 'Catalog changed since the qualified previous release'
    site=Path('/opt/uzenet/uzenet-site');page=site/'roms.html';html=page.read_bytes();text=html.decode()
    assert text.count('<main class="narrow wide">')==1
    has_card='id="contra"' in text
    assert text.count('id="contra"')<=1
    if has_card:
        old_card=text.split('id="contra"',1)[1].split('</section>',1)[0]
        assert any(digest in old_card for digest in (previous['sha256'],m['sha256'])), 'Existing card differs'
    if not a.publish:
        print(json.dumps(dict(ready=True,existing_id=old['id'] if old else None,sha256=m['sha256'],bytes=len(blob))));return
    if not (stage/'catalog-before.json').exists():atomic(stage/'catalog-before.json',json.dumps(dict(previous=old),indent=2).encode(),0o600)
    if not (stage/'roms-before.html').exists():atomic(stage/'roms-before.html',html)
    target=site/'downloads'/m['directory']
    if target.exists():
        for name,digest in m['files'].items():assert sha((target/name).read_bytes())==digest
    else:
        temp=Path(tempfile.mkdtemp(prefix='.'+m['directory'],dir=target.parent))
        try:
            for name in m['files']:shutil.copyfile(public/name,temp/name);(temp/name).chmod(0o644)
            temp.chmod(0o755);os.rename(temp,target)
        finally:
            if temp.exists():shutil.rmtree(temp)
    romdir=Path('/var/lib/uzenet/roms');rom=romdir/('contra-'+m['sha256']+'.uze')
    if not rom.exists():
        with rom.open('xb') as f:f.write(blob);f.flush();os.fsync(f.fileno())
        rom.chmod(0o640);owner=romdir.stat();os.chown(rom,owner.st_uid,owner.st_gid)
    assert sha(rom.read_bytes())==m['sha256'] and page.read_bytes()==html
    current=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    assert current['id']==old['id'] and current['sha256']==old['sha256'] and current['build']==old['build']
    row=old if same else store.update_official_rom(actor[0],old['id'],m['room_rom_id'],m['build'],m['title'],m['version'],
        m['description'],m['release_notes'],m['file_name'],rom.name,len(blob),m['sha256'],'ssh-maintenance')
    card=(stage/'card.html').read_text().replace('@ROM_ID@',str(row['id'])).rstrip()
    assert m['sha256'] in card and f'/api/roms/{row["id"]}/download' in card
    if has_card:
        new,count=re.subn(r'<section\b[^>]*\bid="contra"[^>]*>.*?</section>',lambda _:card.strip(),text,count=1,flags=re.S)
        assert count==1
    else:
        new=text.replace('<main class="narrow wide">','<main class="narrow wide">\n'+card+'\n',1)
    assert page.read_bytes()==html;atomic(page,new.encode())
    record=dict(published=True,id=row['id'],room_rom_id=m['room_rom_id'],build=m['build'],sha256=m['sha256'],
        bytes=len(blob),download=f'https://uzenet.us/api/roms/{row["id"]}/download',release=f'https://uzenet.us/downloads/{m["directory"]}/')
    atomic(stage/'published.json',json.dumps(record,indent=2).encode());print(json.dumps(record))
if __name__=='__main__':main()
