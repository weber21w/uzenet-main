#!/usr/bin/env python3
"""Independent audit writer; producers never wait for storage or retention work."""
import argparse
import datetime as dt
import json
import math
import os
from pathlib import Path
import queue
import re
import signal
import socket
import struct
import threading
import time
import uuid

DEFAULTS = dict(storage_directory='/var/log/uzenet/audit',retention_days=60,
                queue_records=8192,segment_bytes=64*1024*1024,
                socket='/run/uzenet-audit/events.sock',status='/run/uzenet-audit/status.json')
FIELDS=set(('component event connection_id request_id parent_id user_id guest guest_name ip port '
    'protocol rom_id build operation tunnel bytes_in bytes_out status reason duration_ms destination '
    'destination_port scheme certificate_sha256 device_id browser_instance method route client_reported '
    'producer_lost seq pid tid time_ns').split())

def config(path):
    values={**DEFAULTS,**json.loads(Path(path).read_text())}
    if set(values)-set(DEFAULTS):raise ValueError('Unknown audit configuration key')
    for key,lo,hi in [('retention_days',1,3650),('queue_records',64,65536),
                      ('segment_bytes',65536,1024*1024*1024)]:
        if type(values[key]) is not int or not lo<=values[key]<=hi:raise ValueError('Invalid '+key)
    for key in ('storage_directory','socket','status'):
        if not isinstance(values[key],str) or not Path(values[key]).is_absolute():raise ValueError('Absolute path required: '+key)
    return values

class Collector:
    def __init__(self,settings):
        self.settings=settings
        self.queue=queue.Queue(settings['queue_records'])
        self.stop=threading.Event()
        self.run_id=uuid.uuid4().hex
        self.stats=dict(received=0,written=0,queue_dropped=0,storage_dropped=0,
                        invalid=0,producer_lost=0,storage_error=None,last_write_ns=0, durability_uncertain=0,
                        last_access_heartbeat_ns=0)
        self.storage=Path(settings['storage_directory'])
        if self.storage.is_symlink():raise ValueError('Audit directory must not be a symlink')
        self.storage.mkdir(mode=0o700,parents=True,exist_ok=True)
        self.stream=None
        self.current_path=None
        self.unsynced=0
        self.day=None
        self.size=0

    def accept(self,wire,credentials):
        self.stats['received']+=1
        try:
            if len(wire)>4096:raise ValueError('oversize')
            item=json.loads(wire)
            if not isinstance(item,dict) or not isinstance(item.get('event'),str):raise ValueError('invalid')
            clean={}
            for key,value in item.items():
                if key not in FIELDS:continue
                if isinstance(value,str):clean[key]=value[:192]
                elif type(value) in (int,bool) or (type(value) is float and math.isfinite(value)):clean[key]=value
            clean.update(received_ns=time.time_ns(),collector_run=self.run_id,
                         peer_pid=credentials[0],peer_uid=credentials[1],peer_gid=credentials[2])
            # The sender PID is evidence only when the kernel agrees.
            clean['pid']=credentials[0]
            if clean.get('event')=='audit.access_heartbeat':
                self.stats['last_access_heartbeat_ns']=time.time_ns()
            lost=clean.get('producer_lost',0)
            if type(lost) is int and lost>0:self.stats['producer_lost']+=lost
            self.queue.put_nowait(clean)
        except queue.Full:self.stats['queue_dropped']+=1
        except (ValueError,TypeError,UnicodeError):self.stats['invalid']+=1

    def expire(self,now=None):
        now=time.time() if now is None else now
        cutoff=now-self.settings['retention_days']*86400
        for path in self.storage.glob('audit-*.jsonl'):
            if path.is_symlink() or not re.fullmatch(r'audit-\d{8}T\d{6}-[0-9a-f]{32}\.jsonl',path.name):continue
            if self.stream and path==self.current_path:continue
            if path.stat().st_mtime<cutoff:path.unlink()

    def write(self,item):
        now=dt.datetime.now(dt.timezone.utc)
        day=now.strftime('%Y%m%d')
        wire=(json.dumps(item,separators=(',',':'),ensure_ascii=True)+'\n').encode('ascii')
        if not self.stream or day!=self.day or self.size+len(wire)>self.settings['segment_bytes']:
            if self.stream:os.fsync(self.stream.fileno());self.unsynced=0;self.stream.close();self.stream=None
            name='audit-'+now.strftime('%Y%m%dT%H%M%S')+'-'+uuid.uuid4().hex+'.jsonl'
            fd=os.open(self.storage/name,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600)
            self.current_path=self.storage/name
            self.stream=os.fdopen(fd,'wb',buffering=0)
            self.day,self.size=day,0
        view=memoryview(wire)
        while view:
            count=self.stream.write(view)
            if not count:raise OSError('short audit write')
            view=view[count:]
        self.size+=len(wire)
        self.unsynced+=1
        self.stats['written']+=1

    def writer(self):
        flush_at=0;expire_at=0;loss_reported=0;heartbeat_at=0
        while not self.stop.is_set() or not self.queue.empty():
            item=None
            try:
                item=self.queue.get(timeout=.25)
            except queue.Empty:pass
            try:
                if item:self.write(item);item=None
                if not self.stop.is_set() and time.monotonic()-heartbeat_at>=60:
                    self.write(dict(event='audit.heartbeat',time_ns=time.time_ns(),collector_run=self.run_id))
                    heartbeat_at=time.monotonic()
                lost=self.stats['queue_dropped']+self.stats['storage_dropped']
                if lost!=loss_reported:
                    self.write(dict(event='audit.loss',collector_run=self.run_id,time_ns=time.time_ns(),
                                    queue_dropped=self.stats['queue_dropped'],storage_dropped=self.stats['storage_dropped']))
                    loss_reported=lost
                if time.monotonic()-flush_at>=1 and self.stream:
                    self.stream.flush();os.fsync(self.stream.fileno())
                    self.unsynced=0
                    self.stats['last_write_ns']=time.time_ns();flush_at=time.monotonic()
                    self.stats['storage_error']=None
                if time.monotonic()-expire_at>=3600:
                    self.expire();expire_at=time.monotonic()
            except OSError as exc:
                self.stats['storage_error']=type(exc).__name__+':'+str(exc.errno)
                self.stats['durability_uncertain']+=self.unsynced
                self.unsynced=0
                if item:self.stats['storage_dropped']+=1
                if self.stream:
                    try:self.stream.close()
                    except OSError:pass
                    self.stream=None
                # Backoff happens only in this worker, never in a producer.
                self.stop.wait(.25)
        if self.stream:
            try:self.stream.flush();os.fsync(self.stream.fileno());self.stream.close()
            except OSError:self.stats['storage_error']='shutdown_flush_failed'

    def health(self):
        path=Path(self.settings['status'])
        while not self.stop.wait(1):
            value={**self.stats,'time_ns':time.time_ns(),'collector_run':self.run_id,
                   'access_stale':time.time_ns()-self.stats['last_access_heartbeat_ns']>15_000_000_000,
                   'queue_depth':self.queue.qsize(),'retention_days':self.settings['retention_days'],
                   'storage_directory':str(self.storage)}
            try:
                temp=path.with_suffix('.tmp');temp.write_text(json.dumps(value))
                temp.chmod(0o640);temp.replace(path)
            except OSError:pass

    def run(self):
        path=Path(self.settings['socket']);path.parent.mkdir(mode=0o750,parents=True,exist_ok=True)
        if path.exists():
            if not path.is_socket():raise ValueError('Refusing to replace non-socket audit path')
            path.unlink()
        sock=socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM)
        sock.setsockopt(socket.SOL_SOCKET,socket.SO_PASSCRED,1)
        sock.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,4*1024*1024)
        sock.bind(str(path));path.chmod(0o660);sock.settimeout(.5)
        worker=threading.Thread(target=self.writer,daemon=True);worker.start()
        threading.Thread(target=self.health,daemon=True).start()
        self.queue.put(dict(event='audit.started',time_ns=time.time_ns(),collector_run=self.run_id))
        for sig in (signal.SIGTERM,signal.SIGINT):signal.signal(sig,lambda *_:self.stop.set())
        try:
            while not self.stop.is_set():
                try:wire,anc,flags,_=sock.recvmsg(4097,socket.CMSG_SPACE(12))
                except socket.timeout:continue
                cred=next((struct.unpack('3i',data[:12]) for level,kind,data in anc
                           if level==socket.SOL_SOCKET and kind==socket.SCM_CREDENTIALS),None)
                if not cred or flags&socket.MSG_TRUNC:self.stats['invalid']+=1;continue
                self.accept(wire,cred)
        finally:
            sock.close();worker.join(10);path.unlink(missing_ok=True)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--config',default='/etc/uzenet/audit.json')
    Collector(config(parser.parse_args().config)).run()
