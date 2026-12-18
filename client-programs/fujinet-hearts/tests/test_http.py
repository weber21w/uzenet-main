import copy
import http.client
from pathlib import Path
import random
import sys
import threading
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from hearts_engine import *
from hearts_service import GameService,handler,ThreadingHTTPServer
from hearts_adapter import HeartsAdapter


class SharedHTTPTests(unittest.TestCase):
    def setUp(self):
        self.now=1.;self.seq=0
        self.engine=HeartsEngine(lambda:self.now,random.Random(7))
        self.service=GameService(self.engine,lambda:self.now)
        self.http=ThreadingHTTPServer(('127.0.0.1',0),handler(self.service))
        self.worker=threading.Thread(target=self.http.serve_forever,daemon=True);self.worker.start()
        self.bridge=HeartsAdapter(self.http.server_port,lambda:self.now)
        self.tokens=[self.get('/session')[1].decode() for _ in range(3)]
    def tearDown(self):self.http.shutdown();self.http.server_close();self.worker.join(timeout=3)
    def get(self,path):
        c=http.client.HTTPConnection('127.0.0.1',self.http.server_port,timeout=3)
        try:c.request('GET',path);r=c.getresponse();return r.status,r.read()
        finally:c.close()
    def call(self,p,op=STATE,cards=(),seat=2):
        self.now+=.3;self.seq=(self.seq+1)%256;rev=self.engine.tables[0].revision
        wire=bytes([10,self.seq,seat if p==0 else 0,op,0,rev&255,rev>>8,len(cards)])+bytes(cards)+bytes(3-len(cards))+bytes(1)
        if p==0:reply=self.bridge.handle(111,wire)[0]
        else:
            status,reply=self.get('/request?session='+self.tokens[p-1]+'&data='+wire.hex())
            self.assertEqual(status,200)
        self.assertEqual(reply[:4],wire[:3]+bytes(1));self.assertEqual(reply[4:8],bytes([0,0,len(reply)-8,0]))
        return reply[8:]
    def test_full_mixed_match_and_rematch(self):
        for p in range(4):self.call(p)
        t=self.engine.tables[0]
        for _ in range(10000):
            if t.phase==PASSING:
                for p in range(4):self.call(p,PASS_CARDS,t.hands[p][-3:])
            elif t.phase==PLAYING:self.call(t.turn,PLAY_CARD,[t.legal(t.turn)[0]])
            elif t.phase==HAND_OVER:
                for p in range(4):self.call(p,READY)
            else:break
        self.assertEqual(t.phase,MATCH_OVER)
        for p in range(4):
            snapshot=self.call(p);self.assertEqual(snapshot,t.snapshot(p))
            self.assertEqual(list(snapshot[49:49+snapshot[48]]),t.hands[p])
        for p in range(4):self.call(p,READY)
        self.assertEqual(t.scores,[0]*4);self.assertEqual(t.phase,PASSING)
        for p in range(4):self.call(p,LEAVE)
        self.assertEqual(self.engine.tables[0].phase,WAIT)
    def test_tokens_and_slot_mapping(self):
        for slot in range(4):
            self.now+=.3
            wire=bytes([10,slot+1,slot,STATE,0,0,0,0,0,0,0,0])
            reply=self.bridge.handle(444,wire)[0];self.assertEqual(reply[3],0);self.assertEqual(reply[9],slot)
        self.assertEqual(len(set(value[0] for value in self.bridge.sessions.values())),4)
        self.assertEqual(self.get('/request?session='+'0'*32+'&data='+'00'*12)[0],403)
        self.assertEqual(self.get('/request?session='+self.tokens[0]+'&data=00')[0],400)
        self.now+=181;self.service.expire();self.assertFalse(self.service.sessions)


if __name__=='__main__':unittest.main()
