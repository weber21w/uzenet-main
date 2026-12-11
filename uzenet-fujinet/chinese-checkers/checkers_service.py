"""Standalone shared game service. Standard-library HTTP for FujiNet N:."""
import argparse
import json
import logging
from pathlib import Path
import re
import secrets
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit
from urllib.request import build_opener, ProxyHandler, HTTPRedirectHandler, Request
from checkers_engine import CheckersEngine


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs): return None


class GameService:
    def __init__(self, engine=None, clock=time.monotonic):
        self.clock=clock; self.engine=engine or CheckersEngine(clock=clock)
        self.sessions={}; self.lock=threading.RLock()

    def expire(self):
        now=self.clock()
        for token,seen in list(self.sessions.items()):
            if now-seen>=180:
                self.engine.remove((token,0)); self.engine.clients.pop((token,0),None)
                del self.sessions[token]

    def tick(self):
        with self.lock:
            self.expire();self.engine.advance()

    def new_session(self):
        with self.lock:
            self.expire()
            if len(self.sessions)>=128: raise ValueError('Capacity')
            token=secrets.token_hex(16); self.sessions[token]=self.clock()
            return token.encode('ascii')

    def request(self,token,data):
        with self.lock:
            self.expire()
            if token not in self.sessions: raise PermissionError('Expired session')
            if len(data)!=130 or data[0]!=13 or data[2]!=0: raise ValueError('Invalid packet')
            self.sessions[token]=self.clock()
            return self.engine.handle(token,data)[0]

    def lobby_records(self,config,online=True):
        with self.lock:
            self.expire()
            return [dict(game='Chinese Checkers',appkey=config['appkey'],
                         server=config['name']+' '+str(n+1),region=config['region'],
                         serverurl=config['public_url'].rstrip('/')+'/?table='+str(n),
                         status='online' if online else 'offline',maxplayers=t.n,
                         curplayers=sum(p is not None for p in t.players)+t.botmask.bit_count(),clients=config['clients'])
                    for n,t in enumerate(self.engine.tables)]


def handler(service):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self,*args): pass  # Keep session tokens out of access logs.
        def setup(self):
            super().setup(); self.connection.settimeout(5)
        def send(self,status,data,kind='application/octet-stream'):
            self.send_response(status); self.send_header('Content-Type',kind)
            self.send_header('Content-Length',str(len(data)))
            self.send_header('Cache-Control','no-store'); self.end_headers(); self.wfile.write(data)
        def do_GET(self):
            try:
                if len(self.path)>512: raise ValueError('URL too long')
                parsed=urlsplit(self.path)
                query=parse_qs(parsed.query,strict_parsing=True,max_num_fields=3)
                if parsed.path=='/session' and not query:
                    return self.send(200,service.new_session(),'text/plain')
                if parsed.path=='/request' and set(query)=={'session','data'}:
                    if any(len(v)!=1 for v in query.values()): raise ValueError('Duplicate fields')
                    token=query['session'][0]; packet=query['data'][0]
                    if not re.fullmatch('[0-9a-f]{32}',token) or not re.fullmatch('[0-9a-fA-F]{260}',packet):
                        raise ValueError('Bad encoding')
                    return self.send(200,service.request(token,bytes.fromhex(packet)))
                if parsed.path=='/health' and not query: return self.send(200,b'Chinese Checkers protocol 13\n','text/plain')
                if parsed.path=='/' and (not query or (set(query)=={'table'} and len(query['table'])==1
                        and query['table'][0].isdigit() and int(query['table'][0])<8)):
                    return self.send(200,b'Chinese Checkers: connect with a protocol-13 client.\n','text/plain')
                self.send(404,b'Unknown route\n','text/plain')
            except PermissionError: self.send(403,b'Session expired\n','text/plain')
            except (ValueError,IndexError): self.send(400,b'Invalid request\n','text/plain')
        def do_POST(self): self.send(405,b'Use GET\n','text/plain')
    return Handler


def load_lobby(path):
    config=json.loads(Path(path).read_text(encoding='utf-8'))
    for key in ('endpoint','public_url'):
        url=urlsplit(config[key])
        if url.scheme not in ('http','https') or not url.netloc or url.query or url.fragment:
            raise ValueError('Invalid lobby URL')
    if not isinstance(config['appkey'],int) or not 1<=config['appkey']<=255:
        raise ValueError('Use the allocated Chinese Checkers appkey')
    if not config['clients'] or not all(set(c)=={'platform','url'} and c['platform'] and c['url'] for c in config['clients']):
        raise ValueError('Configure real client downloads before registration')
    if not config['name'] or not config['region']: raise ValueError('Missing lobby metadata')
    return config


def publish_lobby(service,config,online=True):
    opener=build_opener(ProxyHandler({}),NoRedirect())
    for record in service.lobby_records(config,online):
        request=Request(config['endpoint'],data=json.dumps(record).encode(),headers={'Content-Type':'application/json'},method='POST')
        with opener.open(request,timeout=2) as response:
            if not 200<=response.status<300: raise ValueError('Lobby rejected registration')
            response.read(4096)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bind',default='127.0.0.1'); p.add_argument('--port',type=int,default=8097)
    p.add_argument('--lobby-config',type=Path,help='Opt in with allocated appkey and published clients')
    a=p.parse_args(); config=load_lobby(a.lobby_config) if a.lobby_config else None
    service=GameService(); stop=threading.Event()
    def maintain():
        while not stop.is_set():
            with service.lock: service.expire()
            if config:
                try: publish_lobby(service,config)
                except (OSError,ValueError) as error: logging.warning('Lobby update failed: %s',type(error).__name__)
            stop.wait(30)
    worker=threading.Thread(target=maintain,daemon=True)
    def bots():
        while not stop.wait(.05):service.tick()
    botworker=threading.Thread(target=bots,daemon=True)
    with ThreadingHTTPServer((a.bind,a.port),handler(service)) as server:
        worker.start();botworker.start()
        print('Chinese Checkers HTTP service on %s:%s'%server.server_address,flush=True)
        try: server.serve_forever()
        except KeyboardInterrupt: pass
        finally:
            stop.set(); worker.join(timeout=20);botworker.join(timeout=5)
            if config:
                try: publish_lobby(service,config,False)
                except (OSError,ValueError): pass


if __name__=='__main__': main()
