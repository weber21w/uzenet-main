#!/usr/bin/env python3
"""Bounded public-archive search/cache worker for the unchanged UNFS wire format.
SPDX-License-Identifier: GPL-3.0-or-later
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing, contextmanager
import hashlib
import json
import logging
import os
from pathlib import Path
import re
import socket
import socketserver
import stat
import sqlite3
import struct
import tempfile
import threading
import time
import zlib

from external_sources import CurlHTTP, FetchError, download_url, enrich_mod, modarchive, vgmrips
from index_catalog import read_metadata, revision
from player_formats import Incompatible, MOUNTS, validate

LOG = logging.getLogger('unfs-external')


@contextmanager
def readonly(path):
    with closing(sqlite3.connect(Path(path).resolve().as_uri()+'?mode=ro',uri=True,timeout=1)) as db:
        yield db


def content_sha(root, relative, maximum):
    """Read a bounded regular file below a trusted root without following links."""
    parts = Path(relative).parts
    if not parts or Path(relative).is_absolute() or any(x in ('.','..') for x in parts):
        return None
    fd = os.open(root,os.O_RDONLY|os.O_DIRECTORY|os.O_NOFOLLOW)
    try:
        for index, part in enumerate(parts):
            child = os.open(part,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK|
                            (os.O_DIRECTORY if index+1 < len(parts) else 0),dir_fd=fd)
            os.close(fd)
            fd = child
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            return None
        digest, count = hashlib.sha256(),0
        while True:
            block = os.read(fd,65536)
            if not block:
                return digest.hexdigest()
            count += len(block)
            if count > maximum:
                return None
            digest.update(block)
    except OSError:
        return None
    finally:
        os.close(fd)


class Cache:
    def __init__(self, config, http=None):
        self.config = config
        self.state = Path(config['state']).resolve()
        self.state.mkdir(parents=True,exist_ok=True)
        self.snapshots = self.state/'snapshots'
        self.snapshots.mkdir(exist_ok=True)
        self.database = self.state/'cache.sqlite3'
        self.http = http or CurlHTTP(self.state/'http')
        self.provider_locks = {name:threading.Lock() for name in ('modarchive','vgmrips')}
        self.snapshot_lock = threading.Lock()
        self.store_lock = threading.Lock()
        with self.connect() as db:
            db.executescript('''
                PRAGMA journal_mode=WAL;
                CREATE TABLE IF NOT EXISTS files(profile,provider,source_id,path,size,crc,sha,metadata,
                    touched REAL,PRIMARY KEY(profile,provider,source_id));
                CREATE TABLE IF NOT EXISTS queries(profile,query,maximum,expires REAL,
                    status,PRIMARY KEY(profile,query,maximum));
                CREATE TABLE IF NOT EXISTS rejected(profile,provider,source_id,maximum,expires REAL,
                    reason,PRIMARY KEY(profile,provider,source_id,maximum));
            ''')

    @contextmanager
    def connect(self):
        with closing(sqlite3.connect(self.database,timeout=1)) as db:
            with db:
                yield db

    def export(self, mount):
        with readonly(self.config['catalog']) as db:
            row = db.execute('SELECT id,root FROM exports WHERE mount=?',(mount,)).fetchone()
        if row is None or mount not in MOUNTS:
            raise ValueError('unknown export')
        root = Path(row[1])
        if root.is_symlink() or not root.is_dir():
            raise ValueError('invalid export root')
        return row[0],root

    def search(self, mount, query, maximum):
        started = time.monotonic()
        budget = min(7.0,float(self.config.get('search_seconds',6.0)))
        deadline = started+budget
        profile = MOUNTS.get(mount)
        if not profile or len(query.encode()) > 40 or any(ord(c)<32 for c in query):
            raise ValueError('invalid search')
        maximum = min(maximum,int(self.config.get('maximum_file_bytes',2*1024*1024)))
        if maximum <= 0:
            raise ValueError('invalid capacity')
        _,root = self.export(mount)
        normalized = query.strip().casefold()
        provider = 'modarchive' if profile == 'mod' else 'vgmrips'
        with self.connect() as db:
            hit = db.execute('SELECT expires FROM queries WHERE profile=? AND query=? AND maximum=?',
                             (profile,normalized,maximum)).fetchone()
        enabled = self.config.get('providers',{}).get(provider,True)
        status = 'cache'
        within_budget = self.disk_usage() < int(self.config.get('cache_bytes',1024*1024*1024))
        if normalized and enabled and within_budget and not (hit and hit[0] > time.time()):
            lock = self.provider_locks[provider]
            if lock.acquire(timeout=.05):
                try:
                    status = self.populate(profile,provider,query,maximum,root,deadline)
                finally:
                    lock.release()
            else:
                status = 'busy; cached results'
        snapshot = self.snapshot(mount,maximum,deadline)
        LOG.info('search profile=%s result=%s seconds=%.3f',profile,status,time.monotonic()-started)
        return snapshot

    def populate(self, profile, provider, query, maximum, root, deadline):
        provider_fn = modarchive if provider == 'modarchive' else vgmrips
        status, accepted, complete = 'ok',0,True
        try:
            for item in provider_fn(self.http,query,maximum,deadline,int(self.config.get('maximum_results',12)),profile=profile):
                if time.monotonic() > deadline-.35:
                    complete = False
                    break
                key = profile,provider,item['id']
                with self.connect() as db:
                    old = db.execute('SELECT path,size,metadata FROM files WHERE profile=? AND provider=? AND source_id=?',key).fetchone()
                    rejected = db.execute('SELECT expires FROM rejected WHERE profile=? AND provider=? AND source_id=? AND maximum=?',(*key,maximum)).fetchone()
                if old and old[1] <= maximum and (root/old[0]).is_file():
                    meta = json.loads(old[2])
                    if not meta['author'] and item['author']:
                        meta['author'] = item['author']
                    with self.connect() as db:
                        db.execute('UPDATE files SET touched=?,metadata=? WHERE profile=? AND provider=? AND source_id=?',
                                   (time.time(),json.dumps(meta),*key))
                    accepted += 1
                    continue
                if rejected and rejected[0] > time.time():
                    continue
                try:
                    raw = self.http.get(download_url(item),maximum+65536,deadline,ttl=0)
                    data = validate(raw,profile,maximum)
                    if provider == 'modarchive':
                        enrich_mod(self.http,item,deadline)
                    self.store(profile,item,data,root)
                    accepted += 1
                except Incompatible as error:
                    with self.connect() as db:
                        db.execute('INSERT OR REPLACE INTO rejected VALUES(?,?,?,?,?,?)',
                                   (*key,maximum,time.time()+86400,str(error)))
                except FetchError as error:
                    complete = False
                    # A source may have a slow/broken download while the other
                    # candidates are still usable. Back off this candidate.
                    with self.connect() as db:
                        db.execute('INSERT OR REPLACE INTO rejected VALUES(?,?,?,?,?,?)',
                                   (*key,maximum,time.time()+60,str(error)[:180]))
                if accepted >= int(self.config.get('maximum_results',12)):
                    break
        except (FetchError,ValueError,KeyError,TypeError) as error:
            status,complete = type(error).__name__,False
        ttl = int(self.config.get('search_ttl',3600)) if complete and accepted else 60
        with self.connect() as db:
            db.execute('INSERT OR REPLACE INTO queries VALUES(?,?,?,?,?)',
                       (profile,query.strip().casefold(),maximum,time.time()+ttl,status))
        return status

    def store(self, profile, item, data, root):
        with self.store_lock:
            self._store(profile,item,data,root)

    def _store(self, profile, item, data, root):
        # The cache lives below the already-authorized export root; Room still
        # opens it component by component with O_NOFOLLOW and checks current ACLs.
        cache = root/'.unfs-external'
        if cache.is_symlink():
            raise ValueError('cache directory is a symlink')
        cache.mkdir(mode=0o750,exist_ok=True)
        digest = hashlib.sha256(data).hexdigest()
        filename = re.sub(r'[^A-Za-z0-9_.-]+','_',item['filename'])[:80].strip('.') or 'music'
        suffix = '.mod' if profile == 'mod' else '.vgm'
        path = cache/(item['provider']+'-'+digest[:20]+'-'+filename+suffix)
        # Count immutable old versions too, not just the latest DB rows.
        used = self.disk_usage()
        if not path.exists() and used+len(data) > int(self.config.get('cache_bytes',1024*1024*1024)):
            raise Incompatible('cache budget exhausted')
        if path.is_symlink():
            raise ValueError('cache file is a symlink')
        if not path.exists():
            CurlHTTP._atomic(path,data)
            path.chmod(0o640)
        embedded = read_metadata(path)
        # GD3 is authoritative for the composition; the pack author/ripper is
        # never substituted for its composer. MOD artist credits come only
        # from the public artist roster, never sample-name guesses.
        metadata = dict(title=embedded.get('title') or item['title'],
                        author=embedded.get('author') or item['author'],
                        collection=embedded.get('collection') or item['collection'],
                        tags=' '.join((item['provider'],item['tags'],embedded.get('tags',''))),
                        instruments=embedded.get('instruments',''),source_id=item['id'],
                        source_url=download_url(item),source_filename=item['filename'])
        with self.connect() as db:
            db.execute('INSERT OR REPLACE INTO files VALUES(?,?,?,?,?,?,?,?,?)',
                       (profile,item['provider'],item['id'],path.relative_to(root).as_posix(),
                        len(data),zlib.crc32(data),digest,json.dumps(metadata),time.time()))

    def snapshot(self, mount, maximum, deadline):
        if not self.snapshot_lock.acquire(timeout=max(.01,deadline-time.monotonic())):
            raise TimeoutError('snapshot busy')
        try:
            return self._snapshot(mount,maximum)
        finally:
            self.snapshot_lock.release()

    def _snapshot(self, mount, maximum):
        profile = MOUNTS[mount]
        with self.connect() as cache:
            files = cache.execute('SELECT path,size,crc,sha,metadata FROM files WHERE profile=? AND size<=? ORDER BY path',
                                  (profile,maximum)).fetchall()
        st = os.stat(self.config['catalog'])
        key = hashlib.sha256((mount+str(maximum)+revision(st)+repr(files)).encode()).hexdigest()
        output = self.snapshots/(key+'.sqlite3')
        if output.is_file():
            return output
        if self.disk_usage()+os.stat(self.config['catalog']).st_size > int(self.config.get('cache_bytes',1024*1024*1024)):
            return Path(self.config['catalog']).resolve()
        fd,tmp = tempfile.mkstemp(dir=self.snapshots,suffix='.sqlite3')
        os.close(fd)
        try:
            with readonly(self.config['catalog']) as source, closing(sqlite3.connect(tmp)) as db:
                source.backup(db)
                row = db.execute('SELECT id,root FROM exports WHERE mount=?',(mount,)).fetchone()
                if row is None:
                    raise ValueError('export removed')
                export,root = row[0],Path(row[1])
                used = {r[0] for r in db.execute('SELECT id FROM entries WHERE export=?',(export,))}
                for rel,size,crc,sha,encoded in files:
                    path = root/rel
                    if not path.is_file() or path.is_symlink() or path.parent.is_symlink() or path.stat().st_size != size:
                        continue
                    meta = json.loads(encoded)
                    duplicate = db.execute('SELECT id,path FROM entries WHERE export=? AND kind=0 AND size=? AND crc=?',
                                           (export,size,crc)).fetchone()
                    if duplicate and content_sha(root,duplicate[1],maximum) == sha:
                        # Enrich a byte-identical local item without making a
                        # duplicate result. Original paths/IDs remain stable.
                        db.execute('UPDATE entries SET author=CASE WHEN author="" THEN ? ELSE author END WHERE export=? AND id=?',
                                   (meta['author'],export,duplicate[0]))
                        fts = db.execute('SELECT rowid FROM search_map WHERE export=? AND entry=?',(export,duplicate[0])).fetchone()
                        if fts:
                            db.execute('UPDATE search SET author=CASE WHEN author="" THEN ? ELSE author END,tags=tags||? WHERE rowid=?',
                                       (meta['author'],' '+meta['tags'],fts[0]))
                        continue
                    ident = int.from_bytes(hashlib.sha256(rel.encode()).digest()[:4],'little') or 1
                    while ident in used:
                        ident = ((ident+1)&0xffffffff) or 1
                    used.add(ident)
                    db.execute('INSERT INTO entries VALUES(?,?,?,?,?,?,?,?,?,?)',
                               (ident,export,0,rel,0,size,revision(path.stat()),crc,meta['title'],meta['author']))
                    cursor = db.execute('INSERT INTO search VALUES(?,?,?,?,?,?)',
                                        (meta['source_filename'],meta['title'],meta['author'],meta['collection'],meta['tags'],meta['instruments']))
                    db.execute('INSERT INTO search_map VALUES(?,?,?)',(cursor.lastrowid,export,ident))
                db.commit()
            os.chmod(tmp,0o640)
            os.replace(tmp,output)
            return output
        finally:
            if os.path.exists(tmp):
                os.unlink(tmp)

    def disk_usage(self):
        total = sum(p.stat().st_size for p in self.state.rglob('*') if p.is_file() and not p.is_symlink())
        with readonly(self.config['catalog']) as db:
            roots = {Path(r[0]) for r in db.execute('SELECT root FROM exports')}
        for root in roots:
            folder = root/'.unfs-external'
            if folder.is_dir() and not folder.is_symlink():
                total += sum(p.stat().st_size for p in folder.iterdir() if p.is_file() and not p.is_symlink())
        return total

    def gc(self):
        # Keep immutable audio files at least a day so an old browser snapshot
        # can still OPEN them. Existing open descriptors survive unlink too.
        cutoff = time.time()-max(86400,int(self.config.get('retention_seconds',30*86400)))
        roots = {}
        for mount,profile in MOUNTS.items():
            try:
                roots[profile] = self.export(mount)[1]
            except ValueError:
                pass
        with self.connect() as db:
            for profile,rel in db.execute('SELECT profile,path FROM files WHERE touched<?',(cutoff,)).fetchall():
                if profile in roots:
                    path = roots[profile]/rel
                    if path.parent == roots[profile]/'.unfs-external' and not path.is_symlink():
                        path.unlink(missing_ok=True)
            db.execute('DELETE FROM files WHERE touched<?',(cutoff,))
            db.execute('DELETE FROM queries WHERE expires<?',(cutoff,))
            db.execute('DELETE FROM rejected WHERE expires<?',(cutoff,))
            referenced = {row[0] for row in db.execute('SELECT path FROM files')}
        for root in set(roots.values()):
            folder = root/'.unfs-external'
            if folder.is_dir() and not folder.is_symlink():
                for path in folder.iterdir():
                    if path.is_file() and not path.is_symlink() and path.relative_to(root).as_posix() not in referenced and path.stat().st_mtime < cutoff:
                        path.unlink()
        for directory in (self.snapshots,self.state/'http'):
            for path in directory.iterdir():
                if path.is_file() and not path.is_symlink() and path.stat().st_mtime < cutoff:
                    path.unlink(missing_ok=True)


def exact(connection, count):
    data = bytearray()
    while len(data) < count:
        block = connection.recv(count-len(data))
        if not block:
            raise EOFError('short local request')
        data.extend(block)
    return bytes(data)


class Request(socketserver.BaseRequestHandler):
    def handle(self):
        self.request.settimeout(8)
        try:
            _,uid,_ = struct.unpack('3i',self.request.getsockopt(socket.SOL_SOCKET,socket.SO_PEERCRED,12))
            if uid not in (0,os.getuid()):
                raise ValueError('untrusted local peer')
            magic,mount_len,query_len,maximum = struct.unpack('<4sBBI',exact(self.request,10))
            if magic != b'UNX1' or not 1 <= mount_len <= 63 or query_len > 40:
                raise ValueError('invalid local request')
            mount = exact(self.request,mount_len).decode('utf-8')
            query = exact(self.request,query_len).decode('utf-8')
            path = self.server.cache.search(mount,query,maximum)
            encoded = os.fsencode(path)
            self.request.sendall(b'UNR1'+struct.pack('<H',len(encoded))+encoded)
        except (OSError,EOFError,ValueError,TimeoutError,sqlite3.Error) as error:
            LOG.warning('request failed: %s',type(error).__name__)
            try:
                self.request.sendall(b'UNR1\0\0')
            except OSError:
                pass


class Server(socketserver.UnixStreamServer):
    def __init__(self, path, cache):
        self.cache = cache
        self.pool = ThreadPoolExecutor(max_workers=4)
        self.slots = threading.BoundedSemaphore(4)
        super().__init__(path,Request)

    def process_request(self, request, address):
        if not self.slots.acquire(blocking=False):
            request.close()
            return
        def work():
            try:
                self.finish_request(request,address)
            except Exception:
                LOG.exception('local request failed')
            finally:
                self.shutdown_request(request)
                self.slots.release()
        self.pool.submit(work)

    def server_close(self):
        super().server_close()
        self.pool.shutdown(wait=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--config',type=Path,required=True)
    parser.add_argument('--search',nargs=2,metavar=('MOUNT','QUERY'))
    parser.add_argument('--maximum',type=int,default=130560)
    parser.add_argument('--gc',action='store_true')
    args = parser.parse_args()
    os.umask(0o027)
    logging.basicConfig(level=logging.INFO,format='%(name)s: %(message)s')
    config = json.loads(args.config.read_text())
    cache = Cache(config)
    if args.gc:
        cache.gc()
    elif args.search:
        print(cache.search(*args.search,args.maximum))
    else:
        path = Path(config['socket'])
        path.parent.mkdir(parents=True,exist_ok=True)
        if path.exists():
            raise SystemExit('Local socket already exists; stop the other worker or remove a stale socket.')
        try:
            with Server(str(path),cache) as server:
                path.chmod(0o600)
                server.serve_forever()
        finally:
            path.unlink(missing_ok=True)


if __name__ == '__main__':
    main()
