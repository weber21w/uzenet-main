"""Bounded HTTP fetching and a pinned-address proxy for the browser process."""
from __future__ import annotations
import http.client
import http.server
import ipaddress
import select
import socket
import ssl
import threading
import urllib.parse

from connection_log import LoggingUnavailable

MAX_BYTES = 4 * 1024 * 1024

class FetchError(ValueError):
    pass

def destination(url, allow_loopback=False):
    try:
        p = urllib.parse.urlsplit(url)
        port = p.port or (443 if p.scheme == 'https' else 80)
    except ValueError as exc:
        raise FetchError('Invalid URL') from exc
    if p.scheme not in ('http','https') or not p.hostname or p.username or p.password:
        raise FetchError('Only HTTP and HTTPS URLs without embedded credentials are supported')
    if not allow_loopback and port not in (80,443):
        raise FetchError('Only web ports 80 and 443 are allowed')
    try:
        answers = socket.getaddrinfo(p.hostname,port,type=socket.SOCK_STREAM)
    except OSError as exc:
        raise FetchError('Hostname lookup failed') from exc
    if not answers:
        raise FetchError('Hostname has no usable address')
    # Reject the entire mixed DNS answer rather than choosing only a public IP.
    for answer in answers:
        ip = ipaddress.ip_address(answer[4][0].split('%')[0])
        if not ip.is_global and not (allow_loopback and ip.is_loopback):
            raise FetchError('Destination is outside the public web')
    return p, answers[0][4][0], port

def connect(url, allow_loopback=False, audit=None, tunnel=False):
    lease=sock=None
    try:
        try:p,address,port=destination(url,allow_loopback)
        except (ValueError,OSError) as exc:
            if audit:
                try:parts=urllib.parse.urlsplit(url);host=parts.hostname or 'invalid'
                except ValueError:host='invalid'
                audit.emit('connection.denied',host=host[:255],reason=type(exc).__name__)
            raise
        family=socket.AF_INET6 if ipaddress.ip_address(address).version==6 else socket.AF_INET
        sock=socket.socket(family,socket.SOCK_STREAM);sock.settimeout(12)
        sock.bind(('::' if family==socket.AF_INET6 else '0.0.0.0',0))
        if audit:
            lease=audit.begin(scheme=p.scheme,host=p.hostname,ip=address,port=port,local_port=sock.getsockname()[1])
        sock.connect((address,port))
        if lease:lease.emit('connection.connected',local_ip=sock.getsockname()[0])
        if p.scheme=='https' and not tunnel:
            sock=ssl.create_default_context().wrap_socket(sock,server_hostname=p.hostname)
        return p,sock,lease
    except BaseException as exc:
        if sock:sock.close()
        if lease:
            try:lease.finish('failed',reason=type(exc).__name__)
            except LoggingUnavailable:pass
        raise

def fetch(url, allow_loopback=False, data=None, content_type=None, audit=None):
    """Resolve and connect to the same validated address, checking redirects."""
    for _ in range(6):
        p,sock,lease = connect(url,allow_loopback,audit)
        connection_type = http.client.HTTPSConnection if p.scheme=='https' else http.client.HTTPConnection
        connection = connection_type(p.hostname,port=p.port,timeout=12)
        connection.sock = sock
        path = urllib.parse.urlunsplit(('', '', p.path or '/', p.query, ''))
        response=None
        try:
            headers = {'User-Agent':'UzenetBrowser/0.1','Accept-Encoding':'identity'}
            if content_type:
                headers['Content-Type'] = content_type
            connection.request('POST' if data is not None else 'GET',path,body=data,headers=headers)
            response = connection.getresponse()
            if response.status in (301,302,303,307,308):
                location = response.getheader('Location')
                if not location:
                    raise FetchError('Redirect has no destination')
                url = urllib.parse.urljoin(url,location)
                if response.status in (301,302,303):
                    data = None
                continue
            if not 200 <= response.status < 300:
                raise FetchError('HTTP status %d' % response.status)
            raw = response.read(MAX_BYTES+1)
            if len(raw)>MAX_BYTES:
                raise FetchError('Document exceeds the 4 MiB limit')
            return url,response.getheader('Content-Type','application/octet-stream'),raw
        except BaseException as exc:
            if lease:lease.finish('failed',reason=type(exc).__name__)
            raise
        finally:
            if response:response.close()
            connection.close()
            if lease:lease.finish()
    raise FetchError('Too many redirects')

class GuardedProxy:
    """Chromium's sole network path; CONNECT sockets are pinned to checked IPs."""
    def __init__(self,allow_loopback=False,audit=None):
        allow = allow_loopback
        active=set();active_lock=threading.Lock();closing=threading.Event()
        class Handler(http.server.BaseHTTPRequestHandler):
            protocol_version = 'HTTP/1.1'
            def setup(self):
                super().setup();self.connection.settimeout(20)
            def log_message(self,*args):
                pass
            def do_CONNECT(self):
                try:
                    _,upstream,lease = connect('https://'+self.path,allow,audit,tunnel=True)
                except (ValueError,OSError):
                    self.send_error(403,'Destination blocked')
                    return
                with active_lock:active.add(upstream)
                incoming=outgoing=0;outcome='closed';reason=None
                try:
                    self.send_response(200,'Connection established')
                    self.end_headers()
                    self.wfile.flush()
                    self.connection.settimeout(20)
                    upstream.settimeout(20)
                    # A finite idle lifetime also prevents abandoned tunnel threads.
                    while not closing.is_set():
                        ready,_,_ = select.select((self.connection,upstream),(),(),20)
                        if not ready:
                            break
                        for source in ready:
                            chunk = source.recv(65536)
                            if not chunk:
                                return
                            (upstream if source is self.connection else self.connection).sendall(chunk)
                            if source is self.connection:outgoing+=len(chunk)
                            else:incoming+=len(chunk)
                except OSError as exc:
                    outcome='failed';reason=type(exc).__name__
                finally:
                    with active_lock:active.discard(upstream)
                    upstream.close()
                    if lease:
                        try:lease.finish(outcome,reason=reason,bytes_in=incoming,bytes_out=outgoing)
                        except LoggingUnavailable:pass
                    self.close_connection = True
            def proxy(self):
                try:
                    if self.headers.get('Upgrade'):
                        raise FetchError('Protocol upgrade unavailable')
                    length = int(self.headers.get('Content-Length','0'))
                    if length<0 or length>MAX_BYTES or self.headers.get('Transfer-Encoding'):
                        raise FetchError('Unsupported request body')
                    p,sock,lease = connect(self.path,allow,audit)
                    connection_type = http.client.HTTPSConnection if p.scheme=='https' else http.client.HTTPConnection
                    upstream = connection_type(p.hostname,port=p.port,timeout=12)
                    upstream.sock = sock
                    with active_lock:active.add(sock)
                    response=None
                    path = urllib.parse.urlunsplit(('', '', p.path or '/',p.query,''))
                    headers = {k:v for k,v in self.headers.items() if k.lower() not in
                               ('proxy-connection','connection','host','accept-encoding')}
                    headers['Accept-Encoding'] = 'identity'
                    headers['Connection'] = 'close'
                    try:
                        upstream.request(self.command,path,self.rfile.read(length) if length else None,headers)
                        response = upstream.getresponse()
                        body = response.read(MAX_BYTES+1)
                        if len(body)>MAX_BYTES:
                            raise FetchError('Response exceeds limit')
                        self.send_response(response.status)
                        for key,value in response.getheaders():
                            if key.lower() not in ('connection','transfer-encoding','content-length','content-encoding'):
                                self.send_header(key,value)
                        self.send_header('Content-Length',str(len(body)))
                        self.send_header('Connection','close')
                        self.end_headers()
                        if self.command!='HEAD':
                            self.wfile.write(body)
                    except BaseException as exc:
                        if lease:lease.finish('failed',reason=type(exc).__name__)
                        raise
                    finally:
                        with active_lock:active.discard(sock)
                        if response:response.close()
                        upstream.close()
                        if lease:lease.finish()
                except (ValueError,OSError,http.client.HTTPException):
                    self.send_error(403,'Destination blocked or unavailable')
                self.close_connection = True
            do_GET = do_POST = do_HEAD = proxy
        self.server = http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
        self.active,self.active_lock,self.closing=active,active_lock,closing
        self.server.daemon_threads = False
        self.thread = threading.Thread(target=self.server.serve_forever,daemon=True)
        self.thread.start()
        self.url = 'http://127.0.0.1:%d' % self.server.server_port
    def close(self):
        self.closing.set()
        self.server.shutdown()
        with self.active_lock:
            for upstream in self.active:
                try:upstream.shutdown(socket.SHUT_RDWR)
                except OSError:pass
        self.server.server_close()
        self.thread.join(timeout=2)
