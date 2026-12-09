#!/usr/bin/env python3
"""Build an immutable UNFS SQLite/FTS5 catalog. No network lookups or inferred authors.
GPL-3.0-or-later. Publish atomically; mounted clients retain their old snapshot.
"""
import argparse, csv, hashlib, json, os, sqlite3, stat, tempfile, zlib
from pathlib import Path

SCHEMA = '''
CREATE TABLE exports(id INTEGER PRIMARY KEY, mount TEXT UNIQUE, root TEXT,
 guest INTEGER, members INTEGER);
CREATE TABLE grants(export INTEGER, uid INTEGER, PRIMARY KEY(export,uid));
CREATE TABLE entries(id INTEGER, export INTEGER, parent INTEGER, path TEXT,
 kind INTEGER, size INTEGER, revision TEXT, crc INTEGER, label TEXT, author TEXT,
 PRIMARY KEY(export,id));
CREATE INDEX entry_parent ON entries(export,parent,id);
CREATE INDEX entry_path ON entries(export,path);
CREATE VIRTUAL TABLE search USING fts5(filename,title,author,collection,tags,instruments,
 tokenize='unicode61 remove_diacritics 2');
CREATE TABLE search_map(rowid INTEGER PRIMARY KEY, export INTEGER, entry INTEGER);
PRAGMA user_version=1;
'''

def revision(s):
    # Must match unfs_service.c. Keep timestamp/inode fields separate from content CRC.
    return ':'.join(str(x) for x in (s.st_dev,s.st_ino,s.st_size,s.st_mtime_ns,s.st_ctime_ns))

def read_metadata(path):
    """Bounded local-file metadata parsing; no lookups or inferred credits."""
    result = dict(title='', author='', collection='', tags='', instruments='')
    with path.open('rb') as source:
        head = source.read(1084)
        size = source.seek(0, os.SEEK_END)
        if path.suffix.lower() == '.mod':
            if len(head) == 1084 and head[1080:1084] in (b'M.K.', b'M!K!', b'4CHN', b'FLT4'):
                text = lambda raw: raw.split(b'\0', 1)[0].decode('latin1').strip()
                result['title'] = text(head[:20])
                result['instruments'] = ' '.join(text(head[20+i*30:42+i*30]) for i in range(31))
        elif head[:4] == b'Vgm ' and len(head) >= 0x20:
            relative = int.from_bytes(head[0x14:0x18], 'little')
            offset = 0x14 + relative
            if relative and offset <= size - 12:
                source.seek(offset)
                tag = source.read(12)
                length = int.from_bytes(tag[8:12], 'little')
                if tag[:4] == b'Gd3 ' and not length % 2 and length <= min(65536, size-offset-12):
                    fields = source.read(length).decode('utf-16le', errors='replace').split('\0')
                    if len(fields) > 1:
                        fields = [field[:512].strip() for field in fields] + [''] * 11
                        result.update(title=fields[0] or fields[1],
                                      collection=fields[2] or fields[3],
                                      author=fields[6] or fields[7],
                                      tags=' '.join(filter(None, (fields[4] or fields[5], fields[8]))))
        elif head[:4] in (b'PSID', b'RSID') and len(head) >= 0x76:
            text = lambda raw: raw.split(b'\0', 1)[0].decode('latin1').strip()
            result.update(title=text(head[0x16:0x36]), author=text(head[0x36:0x56]),
                          tags='Commodore 64 ' + text(head[0x56:0x76]))
        elif head[:5] == b'NESM\x1a' and len(head) >= 0x6e:
            text = lambda raw: raw.split(b'\0', 1)[0].decode('latin1').strip()
            result.update(title=text(head[0x0e:0x2e]), author=text(head[0x2e:0x4e]),
                          tags='Nintendo NES ' + text(head[0x4e:0x6e]))
        elif head.startswith(b'SAP\r\n') or head.startswith(b'SAP\n'):
            source.seek(0)
            header = source.read(4096).split(b'\xff\xff', 1)[0].decode('latin1')
            for line in header.splitlines():
                key, _, value = line.partition(' ')
                value = value.strip().strip('"')
                if key == 'NAME': result['title'] = value
                elif key == 'AUTHOR': result['author'] = value
                elif key == 'DATE': result['tags'] = value
            result['tags'] = 'Atari POKEY ' + result['tags']
    return result


def metadata(path):
    """Compatibility interface for callers interested in MOD-style fields."""
    result = read_metadata(path)
    return result['title'], result['instruments']


def previous_catalog(output):
    if not output.is_file(): return None
    db = None
    try:
        db = sqlite3.connect(output.resolve().as_uri() + '?mode=ro', uri=True)
        # Older catalogs have no path index. Do one full initial rehash rather
        # than performing a full-table scan for every file during migration.
        if db.execute("PRAGMA index_info(entry_path)").fetchall(): return db
    except sqlite3.DatabaseError:
        pass
    if db is not None: db.close()
    return None

def build(config, output):
    output=Path(output); output.parent.mkdir(parents=True,exist_ok=True)
    fd,tmp=tempfile.mkstemp(prefix=output.name+'.',dir=output.parent);os.close(fd)
    count=0
    previous=previous_catalog(output)
    try:
        db=sqlite3.connect(tmp);db.executescript(SCHEMA)
        for export_id,e in enumerate(config['exports'],1):
            root=Path(e['root']).resolve(strict=True);mount=e['mount']
            if not root.is_dir() or not mount.startswith('/') or '..' in mount.split('/') or len(mount.encode())>63:
                raise ValueError('invalid export root/mount')
            db.execute('INSERT INTO exports VALUES(?,?,?,?,?)',(export_id,mount,str(root),bool(e.get('guests',False)),bool(e.get('members',False))))
            for uid in e.get('users',[]):
                if not 0<int(uid)<65535:raise ValueError('invalid account UID')
                db.execute('INSERT INTO grants VALUES(?,?)',(export_id,int(uid)))
            overrides={}
            if e.get('metadata_csv'):
                with open(e['metadata_csv'],newline='',encoding='utf-8-sig') as f:
                    for row in csv.DictReader(f):
                        rel=row['path'];p=Path(rel)
                        if p.is_absolute() or '..' in p.parts:raise ValueError('unsafe CSV path')
                        overrides[p.as_posix()]=row
            suffixes={x.lower() for x in e.get('extensions',[])}
            paths=[]
            for folder,dirs,files in os.walk(root,followlinks=False):
                dirs[:]=sorted(x for x in dirs if x != '.unfs-external' and not (Path(folder)/x).is_symlink())
                for name in sorted(dirs+files):
                    p=Path(folder)/name
                    if p.is_symlink() or not (p.is_dir() or p.is_file()):continue
                    if p.is_file() and suffixes and p.suffix.lower() not in suffixes:continue
                    if p.is_file() and p.stat().st_size>0xffffffff:continue
                    paths.append(p)
            ids={'':0};used=set()
            for p in paths:
                rel=p.relative_to(root).as_posix()
                ident=int.from_bytes(hashlib.sha256(rel.encode()).digest()[:4],'little') or 1
                # IDs are opaque within a mounted snapshot; resolve the expected
                # birthday collisions in large archives instead of rejecting them.
                while ident in used:ident=(ident+1)&0xffffffff or 1
                ids[rel]=ident;used.add(ident)
            for p in paths:
                rel=p.relative_to(root).as_posix();s=p.stat();kind=int(p.is_dir());over=overrides.get(rel,{})
                embedded={} if kind else read_metadata(p)
                # CSV remains authoritative, including explicit blank fields.
                title=over.get('title',embedded.get('title',''))
                author=over.get('author',embedded.get('author',''))
                collection=over.get('collection',embedded.get('collection') or p.parent.relative_to(root).as_posix())
                tags=over.get('tags',embedded.get('tags',''));label=title or p.stem
                instruments=embedded.get('instruments','')
                crc=0
                if not kind:
                    cached=None
                    if previous is not None:
                        cached=previous.execute(
                            'SELECT e.crc FROM entries e JOIN exports x ON x.id=e.export '
                            'WHERE x.mount=? AND x.root=? AND e.path=? AND e.kind=0 AND e.revision=?',
                            (mount,str(root),rel,revision(s))).fetchone()
                    if cached is not None: crc=cached[0]
                    else:
                        with p.open('rb') as f:
                            for block in iter(lambda:f.read(65536),b''):crc=zlib.crc32(block,crc)
                if revision(s)!=revision(p.stat()):raise ValueError('source changed during indexing: '+rel)
                parent=p.parent.relative_to(root).as_posix();parent='' if parent=='.' else parent
                db.execute('INSERT INTO entries VALUES(?,?,?,?,?,?,?,?,?,?)',
                    (ids[rel],export_id,ids[parent],rel,kind,0 if kind else s.st_size,revision(s),crc,label,author))
                cur=db.execute('INSERT INTO search VALUES(?,?,?,?,?,?)',(rel.replace('_',' ').replace('-',' '),title,author,collection,tags,instruments))
                db.execute('INSERT INTO search_map VALUES(?,?,?)',(cur.lastrowid,export_id,ids[rel]));count+=1
        db.commit();db.execute("INSERT INTO search(search) VALUES('optimize')");db.commit();db.close()
        with open(tmp,'rb') as f:os.fsync(f.fileno())
        os.chmod(tmp,0o644);os.replace(tmp,output)
        d=os.open(output.parent,os.O_RDONLY|os.O_DIRECTORY)
        try:os.fsync(d)
        finally:os.close(d)
    finally:
        if previous is not None: previous.close()
        if os.path.exists(tmp):os.unlink(tmp)
    return count

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--config',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();print('Indexed',build(json.loads(a.config.read_text()),a.output),'entries')
