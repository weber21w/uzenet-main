"""Bounded, nonblocking audit metadata transport. No disk or DNS on emit."""
import contextvars
import functools
import ipaddress
import json
import math
import re
import os
import secrets
import socket
import sys
import threading
import time
from urllib.parse import urlsplit

CONTEXT = contextvars.ContextVar('uzenet_audit', default={})
LOCAL = threading.local()
FIELDS = frozenset(('component event connection_id request_id parent_id user_id guest guest_name '
    'ip port protocol rom_id build operation tunnel bytes_in bytes_out status reason duration_ms '
    'destination destination_port scheme certificate_sha256 device_id browser_instance '
    'method route client_reported producer_lost seq pid tid time_ns').split())

def peer_ip(remote, forwarded=''):
    """Trust proxy metadata only from this deployment's loopback proxy."""
    try:
        peer = ipaddress.ip_address(remote)
        if peer.is_loopback and forwarded:
            return str(ipaddress.ip_address(forwarded.split(',')[-1].strip()))
        return str(peer)
    except ValueError:
        return str(remote)[:64] if not forwarded else ''

def bind(**fields):
    CONTEXT.set({**CONTEXT.get(), **{k:v for k,v in fields.items() if k in FIELDS}})

def emit(event, **fields):
    path = os.environ.get('UZENET_AUDIT_SOCKET')
    if not path or getattr(LOCAL, 'emitting', False): return
    LOCAL.emitting = True
    try:
        if getattr(LOCAL, 'pid', None) != os.getpid():
            old = getattr(LOCAL, 'sock', None)
            if old: old.close()
            LOCAL.pid, LOCAL.seq, LOCAL.lost = os.getpid(), 0, getattr(LOCAL,'lost',0)
            LOCAL.sock = None
        if LOCAL.sock is None:
            LOCAL.sock = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
            LOCAL.sock.setblocking(False)
        LOCAL.seq += 1
        data = {**CONTEXT.get(), **fields, 'event':event, 'time_ns':time.time_ns(),
                'pid':os.getpid(), 'tid':threading.get_native_id(), 'seq':LOCAL.seq,
                'producer_lost':LOCAL.lost}
        clean = {}
        for k,v in data.items():
            if k not in FIELDS or v is None: continue
            if isinstance(v,str): clean[k] = v[:192]
            elif type(v) in (int,bool) or (type(v) is float and math.isfinite(v)): clean[k] = v
        wire = json.dumps(clean,separators=(',',':'),ensure_ascii=True).encode('ascii')
        if len(wire)>4096: raise ValueError('audit record too large')
        LOCAL.sock.sendto(wire,path)
        LOCAL.lost = 0
    except (OSError,ValueError,TypeError):
        LOCAL.lost = getattr(LOCAL,'lost',0)+1
    finally:
        LOCAL.emitting = False

def new_id(): return secrets.token_hex(16)

def destination(url):
    try:
        parts = urlsplit(url)
        return dict(destination=parts.hostname or '', destination_port=parts.port or
                    (443 if parts.scheme=='https' else 80),scheme=parts.scheme)
    except (ValueError,TypeError): return dict(destination='invalid')

def install_network_hook(component):
    """Record Python socket destinations, including redirects and background work."""
    if not os.environ.get('UZENET_AUDIT_SOCKET') or getattr(install_network_hook,'installed',False): return
    install_network_hook.installed = True
    def hook(event,args):
        try:
            if event=='socket.connect' and isinstance(args[1],tuple):
                emit('network.connect_attempt',component=CONTEXT.get().get('component',component),
                     destination=str(args[1][0]),destination_port=args[1][1])
            elif event=='urllib.Request':
                emit('network.http_request',component=CONTEXT.get().get('component',component),**destination(args[0]))
        except Exception:
            pass  # Audit failures must never change application behavior.
    sys.addaudithook(hook)

def http_audit(fn):
    @functools.wraps(fn)
    def wrapped(self,environ,start_response):
        started=time.monotonic()
        fields=dict(component='api',request_id=new_id(),
                    ip=peer_ip(environ.get('REMOTE_ADDR',''),environ.get('HTTP_X_FORWARDED_FOR','')),
                    method=environ.get('REQUEST_METHOD',''),route=re.sub(r'/(?:[^/]*[0-9][^/]*|[^/]{32,})', '/:id', environ.get('PATH_INFO','').split('?')[0]))
        token=CONTEXT.set(fields)
        status=500
        emit('http.request')
        def response(code,headers,exc_info=None):
            nonlocal status
            status=int(code.split()[0])
            return start_response(code,headers,exc_info) if exc_info else start_response(code,headers)
        try:
            result=fn(self,environ,response)
            fields=dict(CONTEXT.get())
        except BaseException:
            emit('http.complete',status=500,reason='exception',duration_ms=int((time.monotonic()-started)*1000))
            raise
        finally:
            CONTEXT.reset(token)
        def body():
            count=0
            token=CONTEXT.set(fields)
            try:
                for chunk in result:
                    count+=len(chunk)
                    yield chunk
            finally:
                try:
                    if hasattr(result,'close'):result.close()
                finally:
                    emit('http.complete',status=status,bytes_out=count,duration_ms=int((time.monotonic()-started)*1000))
                    CONTEXT.reset(token)
        return body()
    return wrapped
