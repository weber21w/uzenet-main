"""Run beside the accepted single-file build on uzenet.us; preflight by default."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,sqlite3,struct,sys,zlib

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--publish',action='store_true');a=p.parse_args()
    base=Path(__file__).resolve().parent
    accepted=json.loads((base/'acceptance.json').read_text())
    report=json.loads((base/'build-report.json').read_text())
    blob=(base/'MGABMB4X.UZE').read_bytes();digest=sha(base/'MGABMB4X.UZE')
    assert accepted['passed'] and digest==accepted['package_sha256']==report['package_sha256']
    assert len(blob)==5708288 and len(blob)==report['package_bytes']
    assert accepted['online_maps']==list(range(29))
    assert all(r['both_full_flash_CRCs_match']for r in accepted['sweep']['sweep'])
    assert accepted['results']['three_victory_match'][-1]['returned_to_setup']
    assert accepted['stack']['stack_guard_bytes']==16
    assert all(not r['hit']for r in accepted['stack']['stack_watch'])
    assert min(accepted['results']['gameplay_hz'])>=59.5
    assert {r['map']for r in accepted['steady_speed']}=={0,2}
    assert all(min(r['gameplay_hz'])>=59.0 and r['warmup_seconds']>=2 for r in accepted['steady_speed'])
    assert struct.unpack_from('<I',blob,405)[0]==len(blob)-61952
    for i in range(30):
        at=i*61952;n=struct.unpack_from('<I',blob,at+8)[0]
        assert blob[at:at+6]==b'UZEBOX' and 0<n<=61440
        assert zlib.crc32(blob[at+512:at+512+n])==struct.unpack_from('<I',blob,at+334)[0]
        if i==1:assert b'MB4ADPC0'+bytes([7,0,0,0])in blob[at+512:at+61952]
    sys.path.insert(0,'/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from app import UzeNetApplication
    UzeNetApplication._validate_uze_blob(blob)
    UzeNetApplication._validate_uzenet_release_identity(blob,'MB4ADPC0',7)
    store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
    old=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)
    previous='3f117857391b4659f631f24b2da7b7fc2339ff54a481bfafb2cb26156dbeb960'
    assert old and old['id']==21 and old['published']
    assert (old['build']==3 and old['sha256']==previous)or(old['build']==7 and old['sha256']==digest),'Catalog changed; rebase the release first'
    public=Path('/opt/uzenet/uzenet-site/downloads/megabomber-online-20261214')
    files=['MGABMB4X.UZE','README.txt','acceptance.json','build-report.json','SHA256SUMS.txt']
    for line in (base/'SHA256SUMS.txt').read_text().splitlines():
        expected,name=line.split('  ');assert sha(base/name)==expected
    if public.exists():
        for name in files:assert sha(public/name)==sha(base/name),'Existing download differs'
    print(json.dumps({'preflight':'passed','build':7,'sha256':digest,'url':'https://uzenet.us/downloads/megabomber-online-20261214/MGABMB4X.UZE'}),flush=True)
    if not a.publish:return
    backup=base/'accounts-before-publication.db'
    if not backup.exists():
        fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
        with sqlite3.connect(store.database_path)as db,sqlite3.connect(backup)as target:db.backup(target)
    if not public.exists():
        temp=public.with_name('.megabomber-online-20261214-staging');temp.mkdir(exist_ok=True,mode=0o755)
        for name in files:shutil.copyfile(base/name,temp/name);(temp/name).chmod(0o644)
        os.replace(temp,public)
    if old['sha256']!=digest:
        roms=Path('/var/lib/uzenet/roms');target=roms/('megabomber-ex-'+digest+'.uze')
        if target.exists():assert sha(target)==digest
        else:
            with target.open('xb')as f:f.write(blob)
        owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid);target.chmod(0o640)
        with store.connect()as db:
            actors=db.execute('SELECT user_id FROM account_founders').fetchall();assert len(actors)==1
        old=store.update_official_rom(actors[0][0],21,'MB4ADPC0',7,
            'MegaBomber EX - All maps online','Resident network 7 (2026-12-14)',
            'All 29 arenas online, shared host settings and trophy dismissal, distributed CPU planning, and resident partial flashing in one UZE.',
            'Every console needs this same EX build. Keep MGABMB4X.UZE intact on the SD card; no separate data files. Requires SPI RAM and the current UzeNet endpoint. '
            'Choose UZENET, confirm one local controller, and press START in the Ready lobby. Empty seats become CPUs; clients share CPU planning. '
            'The first human controls setup and level selection. Any human can advance the trophy screen; the selected match length is honored. '
            'After the initial title load, arena changes rewrite only changed flash pages without reset. Known bundled BL5 and public browser boot helpers are checked before use. '
            'Paired emulators verified all 29 maps and 60 updates/s locally. Hardware, WAN latency and four-console runtime remain unqualified. Late joins and CPU replacement are disabled.',
            'MGABMB4X.UZE',target.name,len(blob),digest,'local-deploy')
    result={k:old[k]for k in ('id','room_rom_id','title','build','sha256','published')}
    (base/'publication.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))

if __name__=='__main__':main()
