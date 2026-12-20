import sys,unittest
from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from blokus_engine import *
from test_rules import packet
class Clock:
    def __init__(self):self.now=0
    def __call__(self):return self.now
    def step(self):self.now+=1
class EngineTests(unittest.TestCase):
    def setUp(self):self.clock=Clock();self.e=BlokusEngine(clock=self.clock);self.seq=0
    def call(self,uid,op=STATE,args=(),table=0,rev=None):
        self.clock.step();self.seq+=1;t=self.e.tables[table];req=packet(self.seq,op,table,t.revision if rev is None else rev,args);r=self.e.handle(uid,req)[0];return req,r
    def test_setup_retry_stale_and_turn(self):
        _,r=self.call('host');self.assertEqual(len(r),248);self.assertEqual(r[8:15],bytes([0,0,0,4,15,0,0]))
        self.call('host',CONFIG,[2,2,0]);_,r=self.call('friend');self.assertEqual(r[9],2)
        _,r=self.call('host',FILL_START);self.assertEqual(r[18],10)
        t=self.e.tables[0];before=t.revision;req,r=self.call('host',PLACE,[152,0,0]);self.assertEqual(r[3],0)
        again=self.e.handle('host',req)[0];self.assertEqual(again,r);self.assertEqual(t.revision,before+1)
        _,r=self.call('host',PLACE,[0,0,0],rev=before);self.assertEqual(r[3],1)
        self.assertEqual(t.board.turn,2) # request advanced one due bot
        _,r=self.call('friend',PASS);self.assertEqual(r[3],1)
        self.call('friend',LEAVE);self.assertEqual(t.phase,LEFT);self.call('host',LEAVE);self.assertEqual(self.e.tables[0].phase,WAIT)
    def test_locked_humans_invalid_packets_and_expiry(self):
        self.call('a');self.call('b');_,r=self.call('a',CONFIG,[3,1,1]);self.assertEqual(r[3],1)
        for req in [bytes(12),packet(1,STATE,args=[1]),packet(1,99),packet(1,STATE,8),packet(1,CONFIG,args=[0,3,0])]:
            self.clock.step();r=self.e.handle('a',req);self.assertTrue(not r or r[0][3]==1)
        self.clock.now+=181;self.call('c');self.assertEqual(self.e.tables[0].players,[('c',0),None,None,None])
    def test_full_mixed_game_rematch(self):
        self.call('a');self.call('a',CONFIG,[2,0,0]);self.call('b');self.call('a',FILL_START);t=self.e.tables[0]
        while t.phase==PLAYING:
            if t.botmask&(1<<t.board.turn):self.clock.step();self.e.advance();continue
            uid='a' if t.board.turn==0 else 'b';(op,args),_=choose_bot(t.board,0,197);_,r=self.call(uid,op,args);self.assertEqual(r[3],0)
        self.assertEqual(t.phase,WON);self.assertEqual(t.board.passed,15);self.call('a',READY);self.assertEqual(t.phase,WON);self.call('b',READY);self.assertEqual(t.phase,PLAYING);self.assertEqual(t.botmask,10);self.assertFalse(any(t.board.grid))
if __name__=='__main__':unittest.main()
