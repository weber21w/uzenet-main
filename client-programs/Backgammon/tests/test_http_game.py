"""Mixed direct FujiNet-style HTTP and UzeNet bridge clients on shared tables."""
import copy
import http.client
import json
from pathlib import Path
import random
import sys
import threading
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from backgammon_engine import BackgammonAdapter as Engine, STATE,THROW,TURN,OFFER,ACCEPT,DROP,REMATCH,LEAVE,ROLL,MOVE,WON,LEFT
from backgammon_service import publish_lobby,BaseHTTPRequestHandler,ThreadingHTTPServer
from http_game_fixture import HTTPGame


class SharedGameTests(unittest.TestCase):
    def setUp(self):
        self.now=1.; self.seq=0; self.rng=random.Random(91)
        self.engine=Engine(clock=lambda:self.now,die=lambda:self.rng.randrange(1,7))
        self.game=HTTPGame(self.engine,lambda:self.now)
        self.token=self.get('/session')[1].decode()
    def tearDown(self): self.game.close()
    def get(self,path):
        c=http.client.HTTPConnection('127.0.0.1',self.game.port,timeout=3)
        try:
            c.request('GET',path); r=c.getresponse(); return r.status,r.read()
        finally:c.close()
    def packet(self,op=STATE,moves=(),seat=0,revision=None):
        self.now+=.3; self.seq=(self.seq+1)%256
        rev=self.engine.tables[0].revision if revision is None else revision
        return bytes([9,self.seq,seat,op,0,rev&255,rev>>8,len(moves)])+bytes(sum((list(m) for m in moves),[]))+bytes(12-len(moves)*3)
    def direct(self,packet,token=None):
        status,data=self.get('/request?session='+(token or self.token)+'&data='+packet.hex())
        self.assertEqual(status,200); return data
    def call(self,who,op=STATE,moves=(),seat=2):
        packet=self.packet(op,moves,seat if who==0 else 0)
        reply=self.game.bridge.handle(111,packet)[0] if who==0 else self.direct(packet)
        self.assertEqual(reply[:4],bytes([9,packet[1],packet[2],0]))
        return reply
    def join(self):
        self.call(0); self.call(1)
        self.assertEqual(self.engine.tables[0].players[1],(self.token,0))
        self.assertEqual(self.engine.tables[0].phase,MOVE)
    def test_complete_mixed_game_and_rematch(self):
        self.join()
        for turn in range(1000):
            t=self.engine.tables[0]; who=t.turn
            if t.phase==WON:break
            if t.phase==ROLL:self.call(who,THROW)
            trial=copy.deepcopy(t); moves=[]
            while trial.legal():
                m=self.rng.choice(trial.legal()); moves.append(m[:3]); trial.apply(m)
            self.call(who,TURN,moves)
            for client in (0,1):
                reply=self.call(client)
                self.assertEqual(reply[8:],self.engine.tables[0].snapshot(client))
        self.assertEqual(t.phase,WON)
        self.call(0,REMATCH); self.call(1,REMATCH);self.assertEqual(t.phase,MOVE)
        self.call(1,LEAVE);self.assertEqual(t.phase,LEFT);self.call(0,LEAVE)
    def test_cube_retry_and_session_isolation(self):
        self.join(); t=self.engine.tables[0];t.turn=0;t.phase=ROLL;t.remaining=[0,0];t.bump()
        self.call(0,OFFER);self.call(1,ACCEPT);self.assertEqual((t.cube,t.owner),(2,1))
        p=self.packet(THROW,seat=2);a=self.game.bridge.handle(111,p)[0]
        dice=t.dice[:];self.now+=.3
        self.assertEqual(self.game.bridge.handle(111,p)[0],a);self.assertEqual(t.dice,dice)
        other=self.get('/session')[1].decode()
        self.assertEqual(self.direct(self.packet(),other)[3],1) # Full table, no impersonation.
        self.assertEqual(self.get('/request?session='+'0'*32+'&data='+self.packet().hex())[0],403)
        self.assertEqual(self.get('/request?session='+self.token+'&data='+self.packet(seat=1).hex())[0],400)
        self.assertEqual(self.get('/request?session='+self.token+'&data=00')[0],400)
    def test_lease_forfeit_and_new_session(self):
        self.join();self.now+=119;self.call(0);self.now+=1
        self.game.service.expire();self.assertEqual(self.engine.tables[0].phase,LEFT)
        self.assertEqual(self.engine.tables[0].winner,0)
        self.assertEqual(self.get('/request?session='+self.token+'&data='+self.packet().hex())[0],403)
        self.assertEqual(len(self.get('/session')[1]),32)
    def test_service_restart_does_not_replay_mutation(self):
        self.join()
        self.game.service.sessions.clear()
        p=self.packet(THROW,seat=2)
        self.assertEqual(self.game.bridge.handle(111,p)[0][3],1)
        self.assertNotIn((111,2),self.game.bridge.sessions)
        # A subsequent explicit STATE can establish a new session. No mutation retry.
        self.engine.tables=[type(t)() for t in self.engine.tables]
        self.engine.clients.clear();self.engine.seen.clear()
        self.call(0);self.assertEqual(self.engine.tables[0].phase,0)
    def test_bridge_local_seats_have_distinct_sessions(self):
        for seat in (0,1):
            p=self.packet(seat=seat)
            reply=self.game.bridge.handle(444,p)[0]
            self.assertEqual(reply[:4],bytes([9,p[1],seat,0]))
        a=self.game.bridge.sessions[(444,0)][0]
        b=self.game.bridge.sessions[(444,1)][0]
        self.assertNotEqual(a,b)
        self.assertEqual(self.engine.tables[0].players,[(a,0),(b,0)])
    def test_lobby_registration_to_mock(self):
        self.join();records=[]
        class Lobby(BaseHTTPRequestHandler):
            def log_message(self,*args):pass
            def do_POST(self):
                self.assert_path=self.path
                records.append(json.loads(self.rfile.read(int(self.headers['Content-Length']))))
                self.send_response(200);self.end_headers()
        http=ThreadingHTTPServer(('127.0.0.1',0),Lobby)
        worker=threading.Thread(target=http.serve_forever,daemon=True);worker.start()
        try:
            config=dict(endpoint='http://127.0.0.1:%s/server'%http.server_port,
                        public_url='https://example.invalid',appkey=255,name='Test',region='us',
                        clients=[dict(platform='atari',url='tnfs://example.invalid/backgammon.xex')])
            publish_lobby(self.game.service,config)
            self.assertEqual(len(records),8);self.assertEqual(records[0]['curplayers'],2)
            self.assertEqual(records[0]['serverurl'],'https://example.invalid/?table=0')
            self.assertEqual(records[1]['curplayers'],0)
            publish_lobby(self.game.service,config,False);self.assertEqual(records[-1]['status'],'offline')
        finally:http.shutdown();http.server_close();worker.join(timeout=3)


if __name__=='__main__':unittest.main()
