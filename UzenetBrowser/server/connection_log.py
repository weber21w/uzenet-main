#!/usr/bin/env python3
"""Size-bounded, compressed connection metadata with batched durable admission.

Only the writer touches disk. Network workers wait for a group fsync before
connecting. Old segments are recycled; a broken/full writer refuses new egress.
"""
from __future__ import annotations
import argparse
import contextvars
import datetime as dt
import fcntl
import json
import os
from pathlib import Path
import queue
import sys
import threading
import time
import uuid
import zlib

CURRENT = contextvars.ContextVar('browser_connection_log',default=None)
FIELDS = frozenset(('event time_ns session_id connection_id user_id reported_device '
                    'scheme host ip port local_ip local_port outcome reason bytes_in '
                    'bytes_out duration_ms schema').split())

class LoggingUnavailable(OSError):pass

def records(path):
    """Read committed lines even if a crash prevented the final gzip trailer."""
    decoder=zlib.decompressobj(31);pending=b''
    with Path(path).open('rb') as stream:
        while chunk:=stream.read(65536):
            pending+=decoder.decompress(chunk)
            while b'\n' in pending:
                line,pending=pending.split(b'\n',1)
                yield json.loads(line)

class CompactLog:
    def __init__(self,directory,max_bytes=64*1024*1024,retention_days=60):
        if type(max_bytes) is not int or not 1024*1024<=max_bytes<=16*1024**3:
            raise ValueError('Connection log max_bytes must be 1 MiB through 16 GiB')
        if type(retention_days) is not int or not 1<=retention_days<=3650:raise ValueError('Invalid connection log retention_days')
        self.retention_days=retention_days;self.day=None
        self.directory=Path(directory)
        if self.directory.is_symlink():raise ValueError('Connection log directory cannot be a symlink')
        self.directory.mkdir(parents=True,mode=0o700,exist_ok=True)
        if self.directory.stat().st_mode&0o077:raise ValueError('Connection log directory must be private (0700)')
        self.lock=(self.directory/'.writer.lock').open('a+b')
        os.chmod(self.directory/'.writer.lock',0o600)
        try:fcntl.flock(self.lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except OSError:self.lock.close();raise LoggingUnavailable('Connection logger already running')
        self.max_bytes=max_bytes;self.segment_bytes=min(4*1024*1024,max_bytes//8)
        self.queue=queue.Queue(1024);self.stopping=threading.Event();self.error=None
        self.stream=None;self.compressor=None;self.path=None;self.size=0
        self.thread=threading.Thread(target=self._writer,name='browser-connection-log',daemon=True)
        self.thread.start()
        try:self.emit(event='log.started',schema=1)
        except BaseException:self.close();raise

    def emit(self,**fields):
        if self.stopping.is_set() or self.error:raise LoggingUnavailable('Connection logging unavailable')
        clean={k:v for k,v in fields.items() if k in FIELDS and v is not None}
        for key,value in clean.items():
            if not (type(value) in (str,int,bool) and (not isinstance(value,str) or len(value)<=255)):
                raise ValueError('Invalid connection log field '+key)
        clean['time_ns']=time.time_ns();clean['schema']=1
        blob=json.dumps(clean,separators=(',',':'),ensure_ascii=True).encode()+b'\n'
        if len(blob)>2048:raise ValueError('Oversized connection log record')
        ack=threading.Event();result=[]
        try:self.queue.put_nowait((blob,ack,result))
        except queue.Full:raise LoggingUnavailable('Connection log queue full') from None
        if not ack.wait(3) or not result or result[0] is not None:
            raise LoggingUnavailable('Connection log write failed')

    def _segments(self):
        return sorted(p for p in self.directory.glob('connections-*.jsonl.gz') if p.is_file() and not p.is_symlink())

    def _room(self,extra):
        # Account for allocated 4-KiB blocks, active segment, and lock/dir margin.
        paths=self._segments()
        used=sum(p.stat().st_blocks*512 for p in paths)+8192
        growth=((self.size+extra+4095)//4096)*4096-((self.size+4095)//4096)*4096
        for path in paths:
            if used+growth<=self.max_bytes:return
            if path==self.path:continue
            size=path.stat().st_blocks*512;path.unlink();used-=size
        if used+growth>self.max_bytes:raise LoggingUnavailable('Connection log capacity exhausted')

    def _finish(self):
        if self.stream:
            trailer=self.compressor.flush(zlib.Z_FINISH)
            self._room(len(trailer));self.stream.write(trailer);self.stream.flush();os.fsync(self.stream.fileno())
            self.stream.close();self.stream=None

    def _expire(self):
        today=dt.datetime.now(dt.timezone.utc).date()
        if self.stream and self.day!=today:self._finish()
        cutoff=time.time()-self.retention_days*86400
        for path in self._segments():
            if self.stream and path==self.path:continue
            if path.stat().st_mtime<cutoff:path.unlink()

    def _append(self,blobs):
        today=dt.datetime.now(dt.timezone.utc).date()
        if self.stream and self.day!=today:self._finish()
        raw=b''.join(blobs)
        if self.stream:
            candidate=self.compressor.copy();wire=candidate.compress(raw)+candidate.flush(zlib.Z_SYNC_FLUSH)
            if self.size+len(wire)+64>self.segment_bytes:self._finish()
        if not self.stream:
            stamp=dt.datetime.now(dt.timezone.utc).strftime('%Y%m%dT%H%M%S%f')
            self.path=self.directory/f'connections-{stamp}-{uuid.uuid4().hex[:12]}.jsonl.gz'
            self.day=today
            self.size=0;self.compressor=zlib.compressobj(6,zlib.DEFLATED,31)
            fd=os.open(self.path,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600)
            self.stream=os.fdopen(fd,'wb')
            candidate=self.compressor.copy();wire=candidate.compress(raw)+candidate.flush(zlib.Z_SYNC_FLUSH)
            # Persist directory entry before acknowledging any record in it.
            directory=os.open(self.directory,os.O_RDONLY|os.O_DIRECTORY)
            try:os.fsync(directory)
            finally:os.close(directory)
        self._room(len(wire)+64)
        self.stream.write(wire);self.stream.flush();os.fsync(self.stream.fileno())
        self.compressor=candidate;self.size+=len(wire)
        self._room(0)

    def _writer(self):
        expire_at=0
        while not self.stopping.is_set() or not self.queue.empty():
            if not self.error and time.monotonic()-expire_at>=3600:
                try:self._expire()
                except Exception as exc:
                    self.error=type(exc).__name__
                    print('Browser connection log cleanup unavailable: '+self.error,file=sys.stderr,flush=True)
                expire_at=time.monotonic()
            try:first=self.queue.get(timeout=.05)
            except queue.Empty:continue
            batch=[first];deadline=time.monotonic()+.005
            while len(batch)<64:
                try:batch.append(self.queue.get(timeout=max(0,deadline-time.monotonic())))
                except queue.Empty:break
            error=self.error
            if not error:
                try:self._append([item[0] for item in batch])
                except Exception as exc:
                    self.error=error=type(exc).__name__
                    print('Browser connection logging unavailable: '+error,file=sys.stderr,flush=True)
            for _,ack,result in batch:result.append(error);ack.set()
        try:self._finish()
        except Exception:self.error=self.error or 'shutdown_write_failed'

    def close(self):
        self.stopping.set();self.thread.join(timeout=10)
        if self.thread.is_alive():raise LoggingUnavailable('Connection log shutdown stalled')
        if self.stream:self.stream.close()
        self.lock.close()

class SessionLog:
    def __init__(self,writer,user,device):
        self.writer=writer;self.fields=dict(session_id=uuid.uuid4().hex,user_id=user,reported_device=device.hex())
    def emit(self,event,**fields):self.writer.emit(event=event,**self.fields,**fields)
    def begin(self,**destination):
        lease=ConnectionLog(self,destination);lease.emit('connection.attempt');return lease

class ConnectionLog:
    def __init__(self,session,destination):
        self.session=session;self.fields=dict(connection_id=uuid.uuid4().hex,**destination)
        self.started=time.monotonic();self.done=False
    def emit(self,event,**fields):self.session.emit(event,**self.fields,**fields)
    def finish(self,outcome='closed',**fields):
        if self.done:return
        self.done=True
        self.emit('connection.finished',outcome=outcome,duration_ms=int((time.monotonic()-self.started)*1000),**fields)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('command',choices=('status','export'))
    p.add_argument('--directory',type=Path,default=Path('/var/lib/uzenet-web/connections'))
    p.add_argument('--user-id',type=int);p.add_argument('--ip');p.add_argument('--host');p.add_argument('--session-id')
    p.add_argument('--port',type=int);p.add_argument('--local-port',type=int)
    p.add_argument('--since',help='Inclusive UTC ISO-8601 timestamp');p.add_argument('--until',help='Exclusive UTC ISO-8601 timestamp')
    args=p.parse_args();paths=sorted(args.directory.glob('connections-*.jsonl.gz'))
    if args.command=='status':
        print(json.dumps(dict(segments=len(paths),compressed_bytes=sum(f.stat().st_size for f in paths),
                              allocated_bytes=sum(f.stat().st_blocks*512 for f in paths),
                              oldest_segment=paths[0].name if paths else None,newest_segment=paths[-1].name if paths else None)))
        return
    def stamp(value):
        if not value:return None
        date=dt.datetime.fromisoformat(value.replace('Z','+00:00'))
        if date.tzinfo is None:p.error('Use a timezone in --since/--until')
        return int(date.timestamp()*1_000_000_000)
    since,until=stamp(args.since),stamp(args.until)
    for path in paths:
        if path.is_symlink():continue
        try:
            for item in records(path):
                if any(value is not None and item.get(key)!=value for key,value in
                       (('user_id',args.user_id),('ip',args.ip),('host',args.host),('session_id',args.session_id),('port',args.port),('local_port',args.local_port))):continue
                if since is not None and item['time_ns']<since:continue
                if until is not None and item['time_ns']>=until:continue
                print(json.dumps(item,separators=(',',':')))
        except FileNotFoundError:print('Segment recycled during export: '+path.name,file=sys.stderr)
        except (zlib.error,ValueError) as exc:raise SystemExit(f'Invalid connection log segment: {path.name}: {type(exc).__name__}')

if __name__=='__main__':main()
