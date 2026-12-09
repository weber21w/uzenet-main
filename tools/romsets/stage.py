"""Stage reviewed archive entries as immutable files, a binary manifest, and a test DB."""
import argparse,hashlib,json,re,sqlite3,struct,zipfile,zlib
from pathlib import Path

MAGIC=b'RUCAT3\0\0'
RESERVED={'UZUPD.JRN','UZRECOVR.UZE','ROMUPD.CFG','ROMUPD.UZE'}
def encode_catalog(entries):
    if len(entries)>512:raise ValueError('128K client supports at most 512 entries')
    out=bytearray(MAGIC+struct.pack('<H',len(entries)));ids=set();names=set()
    for e in entries:
        name=e['file_name'];identity=e['id'];size=e['file_size']
        if not re.fullmatch(r'[A-Z0-9_-]{1,8}\.[A-Z0-9_-]{1,3}',name) or name in RESERVED or name in names:raise ValueError('invalid/duplicate destination')
        if not re.fullmatch(r'[A-Z0-9_-]{8}',identity) or identity in ids or not 1<=e['build']<=0xffffffff or not 1<=size<=0x7fffffff:raise ValueError('invalid catalog metadata')
        ids.add(identity);names.add(name)
        rec=bytearray(64);rec[:8]=identity.encode('ascii')
        struct.pack_into('<III',rec,8,e['build'],int(e['crc32'],16),size)
        rec[20]=5 # public, raw exact bytes (including already-padded ROMs)
        rec[22:22+len(name)]=name.encode('ascii')
        title=e['title'].encode('ascii',errors='replace')[:28];rec[35:35+len(title)]=title
        out.extend(rec)
    return bytes(out)

def stage(archive,inventory,output):
    info=json.loads(inventory.read_text(encoding='utf-8'))
    if hashlib.sha256(archive.read_bytes()).hexdigest()!=info['archive_sha256']:raise ValueError('archive changed')
    if output.exists() and any(output.iterdir()):raise ValueError('output must be empty')
    output.mkdir(parents=True,exist_ok=True)
    selected=[e for e in info['files'] if e['kind']!='excluded' and not any(f!='assigned_short_filename' for f in e['flags'])]
    entries=[dict(id=e['id'],build=e['build'],title=e['title'],file_name=e['destination'],file_size=e['transfer_size'],crc32=e['transfer_crc32'],kind=e['kind'],source=e['source_path']) for e in selected]
    binary=encode_catalog(entries) # validate everything before extracting
    with zipfile.ZipFile(archive) as z:
        for e in selected:
            digest=hashlib.sha256();crc=0;size=0
            with z.open(e['source_path']) as src,(output/e['destination']).open('xb') as dst:
                while data:=src.read(1024*1024):dst.write(data);digest.update(data);crc=zlib.crc32(data,crc);size+=len(data)
                padding=b'\xff'*(e['transfer_size']-size);dst.write(padding);crc=zlib.crc32(padding,crc)
            if digest.hexdigest()!=e['sha256'] or f'{crc:08x}'!=e['transfer_crc32']:raise ValueError('inventory mismatch')
    manifest=dict(format='UZENET-ROM-MANIFEST',format_version=3,roms=entries)
    (output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    (output/'catalog.rum').write_bytes(binary)
    with sqlite3.connect(output/'catalog.sqlite') as db:
        db.execute('CREATE TABLE official_roms(room_rom_id TEXT,build INTEGER,title TEXT,version TEXT,file_name TEXT,stored_name TEXT,file_size INTEGER,published INTEGER)')
        db.execute('CREATE TABLE rom_files(id TEXT PRIMARY KEY,build INTEGER,title TEXT,file_name TEXT UNIQUE,stored_name TEXT,file_size INTEGER,crc32 INTEGER)')
        db.executemany('INSERT INTO rom_files VALUES(?,?,?,?,?,?,?)',[(e['id'],e['build'],e['title'],e['file_name'],e['file_name'],e['file_size'],int(e['crc32'],16)) for e in entries])
    print(f'Staged {len(entries)} files ({sum(e["file_size"] for e in entries):,} bytes); no upload/publication performed')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('archive',type=Path);p.add_argument('inventory',type=Path);p.add_argument('output',type=Path)
    a=p.parse_args();stage(a.archive,a.inventory,a.output)
