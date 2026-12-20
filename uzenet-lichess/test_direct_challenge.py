#!/usr/bin/env python3
"""Outgoing challenges use only local HTTP/Room fixtures and disposable accounts."""
import json
import os
from pathlib import Path
import queue
import socket
import subprocess
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs
from test_lichess_sidecar import AccountStore, HERE, TOKEN, UID, compile_fixture, recv_frame, send_frame

GUEST = 43


def request(name=b'Player_123-AB', flags=0x11, minutes=3, increment=3):
    return bytes((11, flags, minutes, increment, len(name))) + name.ljust(20, b'\0')


class Scenario:
    def __init__(self, mode):
        self.mode = mode
        self.events, self.updates = queue.Queue(), queue.Queue()
        self.event_open, self.challenge_sent, self.cancelled = [threading.Event() for _ in range(3)]
        self.stop = threading.Event()
        self.paths, self.errors = [], []
        self.resigns = 0


class HTTP(BaseHTTPRequestHandler):
    def log_message(self, *args): pass

    def json(self, status, payload):
        data = json.dumps(payload).encode()
        self.send_response(status); self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(data))); self.end_headers()
        self.wfile.write(data); self.wfile.flush()

    def stream(self):
        self.send_response(200); self.send_header('Content-Type', 'application/x-ndjson'); self.end_headers()

    def line(self, payload, pretty=False):
        # Whitespace and nested user IDs exercise parsing independently of key order.
        self.wfile.write((json.dumps(payload,separators=None if pretty else (',',':')) + '\n').encode()); self.wfile.flush()

    def check(self):
        assert self.headers.get('Authorization') == 'Bearer ' + TOKEN
        assert 'uzenet-lichess' in self.headers.get('User-Agent', '')
        self.server.scenario.paths.append(self.path)
        return self.server.scenario

    def do_GET(self):
        try:
            s = self.check()
            if self.path == '/api/account/playing?nb=1':
                self.json(200, {'nowPlaying': [{'gameId': 'oldgame1'}] if s.mode == 'busy' else []})
            elif self.path == '/api/stream/event':
                self.stream(); s.event_open.set()
                while not s.stop.is_set():
                    try: event = s.events.get(timeout=.1)
                    except queue.Empty:
                        self.wfile.write(b'\n'); self.wfile.flush(); continue
                    if event is None: return
                    self.line(event)
                    if event.get('type') == 'gameStart': return
            elif self.path == '/api/board/game/stream/direct12':
                self.stream(); self.line(dict(type='gameFull', id='direct12', rated=True,
                    variant={'key': 'standard'}, initialFen='startpos',
                    state=dict(type='gameState', moves='', wtime=180000, btime=180000, status='started')))
                while not s.stop.is_set():
                    try: state = s.updates.get(timeout=.1)
                    except queue.Empty: continue
                    if state is None: return
                    self.line(state)
                    if state.get('status') != 'started': return
            else: raise AssertionError('Unexpected GET ' + self.path)
        except (BrokenPipeError, ConnectionResetError): pass
        except Exception as exc:
            self.server.scenario.errors.append(str(exc)); self.json(500, {'error': 'Fixture failed'})

    def do_POST(self):
        try:
            s = self.check(); body = self.rfile.read(int(self.headers.get('Content-Length', 0)))
            if self.path == '/api/board/seek':
                assert s.event_open.is_set()
                assert parse_qs(body.decode()) == {'rated':['false'],'time':['10'],
                    'increment':['5'],'variant':['standard'],'color':['random']}
                self.stream()
                s.events.put(dict(type='gameStart',game={'gameId':'direct12','color':'white','hasMoved':False}))
            elif self.path == '/api/challenge/Player_123-AB':
                assert s.event_open.is_set(), 'Challenge preceded account stream'
                assert parse_qs(body.decode()) == {'rated': ['true'], 'clock.limit': ['180'],
                    'clock.increment': ['3'], 'variant': ['standard'], 'color': ['black' if s.mode=='black' else 'random'], 'keepAliveStream': ['true']}
                if s.mode == 'http-error': self.json(400, {'error': 'No such user'}); return
                self.stream()
                # A nested user ID before the root challenge ID must not be selected.
                challenge = dict(challenger={'id': 'wrong123'}, id='direct12', status='created')
                self.line({'challenge': challenge} if s.mode == 'wrapped' else challenge,pretty=True)
                s.challenge_sent.set()
                if s.mode == 'decline': self.line({'done': 'declined'}); return
                if s.mode == 'ended': self.line({'done': 'canceled'}); return
                if s.mode == 'eof': return
                if s.mode in ('cancel',):
                    while not s.cancelled.wait(.1):
                        if s.stop.is_set(): return
                        self.wfile.write(b'\n'); self.wfile.flush()
                    return
                game_id = 'other123' if s.mode == 'wrong-game' else 'direct12'
                s.events.put(dict(type='gameStart', game={'gameId': game_id, 'color': 'black' if s.mode=='black' else 'white', 'hasMoved': False}))
                self.line({'done': 'accepted'})
            elif self.path == '/api/challenge/direct12/cancel':
                s.cancelled.set(); self.json(200, {'ok': True})
            elif self.path == '/api/board/game/direct12/resign':
                s.resigns += 1; self.json(200, {'ok': True})
                s.updates.put(dict(type='gameState', moves='', status='resign', winner='white' if s.mode=='black' else 'black'))
            else: raise AssertionError('Unexpected POST ' + self.path)
        except (BrokenPipeError, ConnectionResetError): pass
        except Exception as exc:
            self.server.scenario.errors.append(str(exc)); self.json(500, {'error': 'Fixture failed'})


def scenario(root, binary, mode, payload=None, uid=UID, expected_error=None, guest_humans=False):
    s = Scenario(mode)
    http = ThreadingHTTPServer(('127.0.0.1', 0), HTTP); http.daemon_threads=True; http.scenario=s
    threading.Thread(target=http.serve_forever, daemon=True).start()
    listener = socket.socket(); listener.bind(('127.0.0.1', 0)); listener.listen(1); listener.settimeout(8)
    compile_fixture(HERE/'uzenet-lichess.c', binary, listener.getsockname()[1])
    env = dict(os.environ, UZENET_DB_PATH=str(root/'accounts.db'), UZENET_SESSION_SECRET='direct-fixture-session-secret-at-least-32-characters',
               LICHESS_GUEST_AI_USER_ID=str(UID), LICHESS_API_BASE=f'http://127.0.0.1:{http.server_port}')
    env['LICHESS_GUEST_HUMAN']='1' if guest_humans else '0'
    process = subprocess.Popen([str(binary)], env=env)
    connection = None
    try:
        connection, _ = listener.accept(); connection.settimeout(8)
        def until(kind):
            while True:
                who, message=recv_frame(connection)
                assert who==uid
                if message[0]==kind: return message
                assert message[0]!=0x82 or kind==0x82, 'Unexpected game start'
        send_frame(connection,b'\x01\x01\0\0',uid)
        hello=until(0x81)
        assert hello[2] == ((30 if guest_humans else 14) if uid==GUEST else 12),hello
        send_frame(connection,payload if payload is not None else request(),uid)
        if mode in ('cancel',):
            assert s.challenge_sent.wait(5)
            send_frame(connection,b'\x0a',uid)
            send_frame(connection,b'\x06\x39\0\0',uid); until(0x86)
            assert s.cancelled.wait(5), 'Pending challenge was not canceled'
            assert s.resigns==0
        elif expected_error is not None:
            error=until(0x85); assert error[1]==expected_error,(mode,error)
            if mode in ('decline','ended','eof','wrong-game'): assert s.cancelled.wait(5)
        else:
            game=until(0x82)
            expected=(0x10,10,5,0,8) if mode=='guest-human' else (0x15 if mode=='black' else 0x11,3,3,1 if mode=='black' else 0,8)
            assert game[1:6]==bytes(expected) and game[6:]==b'direct12',game
            if mode=='guest-human':
                send_frame(connection,bytes((2,8,10,5)),UID)
                while True:
                    who,message=recv_frame(connection)
                    if who==UID: assert message[:2]==bytes((0x85,8));break
            send_frame(connection,b'\x0a',uid)
            send_frame(connection,b'\x06\x39\0\0',uid);until(0x86)
            assert not s.cancelled.is_set() and not s.resigns,'Disconnect touched an active human game'
            send_frame(connection,b'\x04',uid);assert until(0x84)[1]==2;assert s.resigns==1
        if mode=='reject': assert not s.paths,s.paths
        if mode=='busy': assert s.paths==['/api/account/playing?nb=1']
        assert not s.errors,s.errors
    finally:
        s.stop.set();s.cancelled.set();s.events.put(None);s.updates.put(None)
        process.terminate()
        try: process.wait(timeout=4)
        except subprocess.TimeoutExpired: process.kill();process.wait()
        if connection: connection.close()
        listener.close();http.shutdown();http.server_close()
    print('PASS: direct challenge',mode)



def acceptance_race(root):
    """Hold the same game-start lock used by CANCEL until acceptance arrives."""
    s=Scenario('accept')
    http=ThreadingHTTPServer(('127.0.0.1',0),HTTP);http.daemon_threads=True;http.scenario=s
    threading.Thread(target=http.serve_forever,daemon=True).start()
    source=root/'race.c';binary=root/'race'
    source.write_text('#define main relay_main\n#include '+json.dumps(str(HERE/'uzenet-lichess.c'))+'\n#undef main\n'+r'''#include <assert.h>
int main(void){
 client_t client={0};client.prefs_loaded=1;client.prefs.has_token=1;client.user_id=42;
 strcpy(client.prefs.token,"lip_sidecar_personal_test_token");
 pthread_mutex_init(&client.outq_mutex,NULL);assert(!lichess_init());
 SeekWorkerArgs *args=calloc(1,sizeof(*args));assert(args);
 args->client=&client;args->flags=0x11;args->minutes=3;args->increment=3;
 strcpy(args->username,"Player_123-AB");
 pthread_mutex_lock(&g_game_start_mutex);
 pthread_t tid;assert(!pthread_create(&tid,NULL,seek_thread_main,args));
 for(int i=0;i<500 && !client.event_found;++i)usleep(10000);
 assert(client.event_found);client.seek_quit=1;
 pthread_mutex_unlock(&g_game_start_mutex);pthread_join(tid,NULL);
 assert(!client.in_game && !client.stream_started);
 u8 message[64],length;
 while(!lch_dequeue_from_client(&client,message,&length))assert(message[0]!=LCH_SV_GAME_START);
 pthread_mutex_destroy(&client.outq_mutex);lichess_shutdown();return 0;
}
''')
    try:
        compile_fixture(source,binary)
        subprocess.run([str(binary)],env=dict(os.environ,LICHESS_API_BASE=f'http://127.0.0.1:{http.server_port}'),check=True,timeout=12)
        assert s.cancelled.is_set() and s.resigns==0
        assert '/api/board/game/stream/direct12' not in s.paths
        assert not s.errors,s.errors
    finally:
        s.stop.set();s.events.put(None);s.updates.put(None);http.shutdown();http.server_close()
    print('PASS: accepted challenge canceled before GAME_START without resigning')


def main():
    with tempfile.TemporaryDirectory(prefix='lichess-direct-') as temp:
        root=Path(temp);store=AccountStore(str(root/'accounts.db'),'direct-fixture-pepper-at-least-32-characters',scrypt_n=1024)
        store.initialize();now=int(time.time())
        with store.connect() as db:
            for uid in (UID,GUEST):
                db.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(?,?,?,'active',?,?)",
                           (uid,str(uid),'unused',now,now))
        store.set_lichess_account(UID,'fixture','Fixture',TOKEN,['board:play'],'direct-fixture-session-secret-at-least-32-characters')
        acceptance_race(root)
        binary=root/'relay'
        for mode in ('accept','wrapped','cancel','black'):
            scenario(root,binary,mode,request(flags=0x15) if mode=='black' else None)
        for mode,error in (('decline',10),('ended',11),('eof',3),('wrong-game',4),('busy',4),('http-error',3)):
            scenario(root,binary,mode,expected_error=error)
        for payload,error,uid in ((request(),2,GUEST),(request(b'a/b'),12,UID),
                (request(b'A'),12,UID),(request(flags=8),1,UID),(request(minutes=1,increment=0),9,UID),
                (request(minutes=0,increment=0),9,UID),(request()[:-1],12,UID)):
            scenario(root,binary,'reject',payload,uid,error)
        scenario(root,binary,'guest-human',bytes((2,0x11,10,5)),GUEST,guest_humans=True)
        scenario(root,binary,'busy',bytes((2,0x11,10,5)),GUEST,4,guest_humans=True)
        scenario(root,binary,'reject',request(),GUEST,2,guest_humans=True)
        scenario(root,binary,'reject',bytes((2,0x11,3,3)),GUEST,9,guest_humans=True)


if __name__=='__main__': main()
