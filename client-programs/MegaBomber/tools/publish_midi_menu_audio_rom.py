"""Publish the accepted MIDI audio ROM alone; preserve the entire EX entry."""
import argparse,binascii,gzip,hashlib,json,os,shutil,sqlite3,struct,sys,zlib
from pathlib import Path

def sha(path):
    h=hashlib.sha256()
    with path.open('rb')as f:
        while block:=f.read(1024*1024):h.update(block)
    return h.hexdigest()

def canonical(value):return hashlib.sha256(json.dumps(value,sort_keys=True).encode()).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--publish',action='store_true');a=p.parse_args()
    base=Path(__file__).resolve().parent;c=json.loads((base/'release.json').read_text())
    rom=base/'MGABMBER.UZE';blob=rom.read_bytes();assert sha(rom)==c['sha256']and len(blob)==2072064
    assert blob[409]==2 and struct.unpack_from('<I',blob,405)[0]==len(blob)-61952
    for at in [0]+[(m+1)*61952 for m in range(29)]+[3858*512]:
        n=struct.unpack_from('<I',blob,at+8)[0]
        assert blob[at:at+6]==b'UZEBOX'and 0<n<=61440
        assert zlib.crc32(blob[at+512:at+512+n])==struct.unpack_from('<I',blob,at+334)[0]
    for m in range(30):
        meta=blob[(3979+m)*512:(3980+m)*512]
        assert meta[:8]==b'MBR1'+bytes([m,240,20,1])
        assert struct.unpack_from('<H',meta,510)[0]==binascii.crc_hqx(meta[:510],0xffff)
        at=61952 if m==29 else(3858*512 if m==0 else(m+1)*61952)
        program=blob[at+512:at+61952]
        for page in range(240):assert struct.unpack_from('<H',meta,16+page*2)[0]==binascii.crc_hqx(program[page*256:(page+1)*256],0xffff)
        sector,count,fmt,crc,size=struct.unpack_from('<HBBHH',meta,8)
        bank=blob[sector*512:(sector+count)*512]
        assert fmt==1 and len(bank)==count*512 and 0<size<=len(bank)and binascii.crc_hqx(bank,0xffff)==crc
    sys.path.insert(0,'/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from app import UzeNetApplication
    UzeNetApplication._validate_uze_blob(blob)
    UzeNetApplication._validate_uzenet_release_identity(blob,'MB4MIDI0',c['build'])
    store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
    old=store.get_official_rom_by_room_id('MB4MIDI0',include_unpublished=True)
    ex=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)
    assert old and old['id']==20 and old['published']
    assert(old['build'],old['sha256'])in[(c['previous_build'],c['previous_sha256']),(c['build'],c['sha256'])]
    assert ex and ex['id']==21 and canonical(ex)==c['ex_row_sha256']
    ex_path=Path('/var/lib/uzenet/roms')/ex['stored_name'];assert sha(ex_path)==c['ex_sha256']
    with store.connect()as db:
        ex_history=[dict(r)for r in db.execute('SELECT * FROM official_rom_releases WHERE rom_id=21 ORDER BY id')]
        maximum=db.execute('SELECT COALESCE(MAX(build),0) FROM official_rom_releases WHERE rom_id=20').fetchone()[0]
    assert old['sha256']==c['sha256']or maximum<c['build']
    public=Path('/opt/uzenet/uzenet-site/downloads')/c['release_directory']
    if public.exists():assert [p.name for p in public.iterdir()]==['MGABMBER.UZE']and sha(public/'MGABMBER.UZE')==c['sha256']
    print(json.dumps({'preflight':'passed','MIDI_build':c['build'],'sha256':c['sha256'],'EX_row_sha256':canonical(ex),'EX_file_sha256':sha(ex_path),'url':'https://uzenet.us/downloads/'+c['release_directory']+'/MGABMBER.UZE'}),flush=True)
    if not a.publish:return
    backup=base/'accounts-before-publication.db.gz'
    if not backup.exists():
        assert shutil.disk_usage(base).free>Path(store.database_path).stat().st_size*1.25+64*1024*1024
        raw=base/'accounts-before-publication.db.part';packed=base/'accounts-before-publication.db.gz.part'
        for path in(raw,packed):
            fd=os.open(path,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
        with sqlite3.connect(store.database_path)as db,sqlite3.connect(raw)as target:db.backup(target)
        with raw.open('rb')as src,gzip.open(packed,'wb',compresslevel=1)as dst:shutil.copyfileobj(src,dst,1024*1024)
        check=hashlib.sha256()
        with gzip.open(packed,'rb')as src:
            while block:=src.read(1024*1024):check.update(block)
        assert check.hexdigest()==sha(raw);os.replace(packed,backup);raw.unlink()
    if not public.exists():
        staging=public.with_name('.'+public.name+'-staging');staging.mkdir(mode=0o755)
        shutil.copyfile(rom,staging/'MGABMBER.UZE');(staging/'MGABMBER.UZE').chmod(0o644);os.replace(staging,public)
    if old['sha256']!=c['sha256']:
        roms=Path('/var/lib/uzenet/roms');target=roms/('megabomber-midi-'+c['sha256']+'.uze')
        if target.exists():assert sha(target)==c['sha256']
        else:
            with target.open('xb')as f:f.write(blob)
        owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid);target.chmod(0o640)
        # Recheck the selected releases after the backup, before the one-row update.
        assert store.get_official_rom_by_room_id('MB4MIDI0',include_unpublished=True)==old
        assert store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)==ex
        with store.connect()as db:actors=db.execute('SELECT user_id FROM account_founders').fetchall();assert len(actors)==1
        old=store.update_official_rom(actors[0][0],20,'MB4MIDI0',c['build'],c['title'],c['version'],c['description'],c['release_notes'],'MGABMBER.UZE',target.name,len(blob),c['sha256'],'local-deploy')
    assert store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)==ex
    assert sha(ex_path)==c['ex_sha256']
    with store.connect()as db:assert [dict(r)for r in db.execute('SELECT * FROM official_rom_releases WHERE rom_id=21 ORDER BY id')]==ex_history
    assert old['sha256']==c['sha256']and old['build']==c['build']and old['published']
    result={k:old[k]for k in('id','room_rom_id','title','build','sha256','published')}
    result.update(EX_metadata_file_and_release_history_unchanged=True,public_files=['MGABMBER.UZE'])
    (base/'publication.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)

if __name__=='__main__':main()
