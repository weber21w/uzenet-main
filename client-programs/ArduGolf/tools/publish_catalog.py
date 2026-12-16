#!/usr/bin/env python3
"""Publish a staged ArduGolf release through the audited official-ROM catalog.

Run on uzenet.us with maintenance SSH. Only this title, its immutable download
folder and its downloads-page card change. No account credentials are read.
Preflight is the default; --publish applies the already validated release.
"""
import argparse,hashlib,json,os,re,shutil,sys,tempfile
from pathlib import Path

def sha(data):return hashlib.sha256(data).hexdigest()
def atomic(path,data,mode=0o644):
    fd,name=tempfile.mkstemp(prefix='.'+path.name+'.',dir=path.parent)
    try:
        with os.fdopen(fd,'wb') as out:
            os.fchmod(out.fileno(),mode);out.write(data);out.flush();os.fsync(out.fileno())
        os.replace(name,path)
    finally:Path(name).unlink(missing_ok=True)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('stage',type=Path);p.add_argument('--publish',action='store_true')
    args=p.parse_args();stage=args.stage.resolve()
    m=json.loads((stage/'manifest.json').read_text())
    assert m['room_rom_id']=='ARDUGLF1' and m['file_name']=='ARDUGOLF.UZE'
    assert m['build']==2026121604 and m['directory']=='ardugolf-patch24'
    public=stage/'public';blob=(public/m['file_name']).read_bytes()
    assert len(blob)==82976 and sha(blob)==m['sha256']=='5256f75927059e5b6afaa8a3b8a326fda231f484923b136d00ce050233b2c395'
    for name,digest in m['files'].items():
        assert Path(name).name==name and sha((public/name).read_bytes())==digest,name
    validation=json.loads((public/'validation.json').read_text())
    assert validation['sha256']==m['sha256'] and validation['single_padded_uze']
    checks=validation['validation']
    assert checks['build_and_host_sanitizers']=='pass'
    assert checks['precision_angle_power_wrap_limits_release_and_indicator']=='pass'
    aim=checks['aiming_timing']
    assert aim['views']==160 and aim['publish_intervals']==4960
    assert aim['missed_deadlines']==aim['unsafe_publish_completions']==0
    features=checks['bounce_marker_pixels_and_actual_avr_forecast']
    assert len(features)==2 and all(f['bounce_markers']['visible_diamonds']>0 and f['preview']['live_ball_preserved'] for f in features)
    pair=checks['paired_serene_gameplay']
    assert pair['passed'] and pair['course_id']==1 and len(pair['holes'])==2
    assert pair['precision_aim_sync_and_spectator_isolation'] and pair['stack_guard_bytes']==64
    # This release explicitly documents measured heavy-shot frame misses.
    # Verify that evidence rather than inheriting Patch 23's narrower zero-miss claim.
    probe=checks['paired_timing_probe']
    assert {p['client']:p['missed_deadlines'] for p in probe}=={0:3,1:4}
    assert all(p['intervals']==511 and p['unsafe_publish_completions']==0 and p['longest_interval_vsyncs']==3 for p in probe)
    comparison=checks['matching_shot_baseline_comparison']
    assert comparison['baseline_sha256']=='9058169fb2e135bbe1dcb3f124e16e0bdf45bfac14ee7170f2351737ae58eb86'
    assert comparison['identical_final_physics'] and comparison['baseline_and_candidate_missed_update_ids']==[244]
    assert checks['known_limitations'] and 'occasional' in m['release_notes'].lower()
    proof=json.loads((public/'source-reproduction.json').read_text())
    assert proof['passed'] and proof['rom_sha256']==m['sha256']
    sys.path.insert(0,'/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from app import UzeNetApplication
    UzeNetApplication._validate_uze_blob(blob)
    # Legacy ROMs may have no release marker; any present marker must agree.
    UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
    store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
    with store.connect() as db:
        actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
        assert actor,'Existing founder publication account was not found'
    old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    already=old is not None and old['build']==m['build'] and old['sha256']==m['sha256']
    assert already or (old and old['id']==46 and old['build']==2026121603 and old['sha256']=='9058169fb2e135bbe1dcb3f124e16e0bdf45bfac14ee7170f2351737ae58eb86'),'ArduGolf catalog entry changed; refusing to overwrite it'
    site=Path('/opt/uzenet/uzenet-site');page=site/'roms.html'
    html=page.read_bytes();text=html.decode()
    card=(stage/'card.html').read_text().rstrip()
    assert card.count('id="ardugolf"')==1 and m['sha256'] in card
    assert f'/downloads/{m["directory"]}/{m["file_name"]}' in card
    previous=re.search(r'  <section class="card pageCard" id="ardugolf">.*?</section>',text,re.S)
    assert text.count('id="ardugolf"')==(1 if previous else 0)
    if previous:new=text[:previous.start()]+card+text[previous.end():]
    else:
        anchor=re.search(r'<main\b[^>]*>',text);assert anchor
        new=text[:anchor.end()]+'\n'+card+text[anchor.end():]
    if not args.publish:
        print(json.dumps({'ready':True,'existing_id':old['id'] if old else None,'build':m['build'],'sha256':m['sha256'],'files':sorted(m['files'])}))
        return
    if not (stage/'catalog-before.json').exists():atomic(stage/'catalog-before.json',json.dumps({'current':old}).encode(),0o600)
    if not (stage/'roms-before.html').exists():atomic(stage/'roms-before.html',html)
    target=site/'downloads'/m['directory']
    if target.exists():
        for name,digest in m['files'].items():assert sha((target/name).read_bytes())==digest
    else:
        temp=Path(tempfile.mkdtemp(prefix='.'+m['directory']+'-',dir=target.parent))
        try:
            for name in m['files']:
                shutil.copyfile(public/name,temp/name);(temp/name).chmod(0o644)
            temp.chmod(0o755);os.rename(temp,target)
        finally:
            if temp.exists():shutil.rmtree(temp)
    romdir=Path('/var/lib/uzenet/roms');rom=romdir/('ardugolf-'+m['sha256']+'.uze')
    if not rom.exists():
        with rom.open('xb') as out:out.write(blob);out.flush();os.fsync(out.fileno())
        owner=romdir.stat();os.chown(rom,owner.st_uid,owner.st_gid);rom.chmod(0o640)
    assert sha(rom.read_bytes())==m['sha256']
    assert store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)==old,'Catalog changed during staging'
    assert page.read_bytes()==html,'Downloads page changed during staging'
    if not already:
        assert not store.find_official_rom_release_by_sha256(m['sha256'])
        row=store.update_official_rom(actor[0],old['id'],m['room_rom_id'],m['build'],m['title'],m['version'],m['description'],m['release_notes'],
            m['file_name'],rom.name,len(blob),m['sha256'],'ssh-maintenance')
    else:row=old
    assert row['published'] and row['sha256']==m['sha256']
    if new!=text:atomic(page,new.encode())
    result={'published':True,'id':row['id'],'room_rom_id':m['room_rom_id'],'build':m['build'],'sha256':m['sha256'],
            'download':f'https://uzenet.us/api/roms/{row["id"]}/download','static_download':f'https://uzenet.us/downloads/{m["directory"]}/{m["file_name"]}'}
    atomic(stage/'published.json',json.dumps(result,indent=2).encode());print(json.dumps(result))

if __name__=='__main__':main()
