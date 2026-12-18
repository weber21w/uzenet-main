import sys,unittest,random
from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from dominoes_engine import *
from test_rules import packet
class Clock:
    def __init__(self):self.now=0
    def __call__(self):return self.now
    def step(self):self.now+=1
class EngineTests(unittest.TestCase):
    def setUp(self):self.clock=Clock();self.e=DominoesEngine(clock=self.clock,rng=random.Random(197));self.seq=0
    def call(self,uid,op=STATE,args=(),table=0,rev=None):
        self.clock.step();self.seq+=1;t=self.e.tables[table];q=packet(self.seq,op,table,t.revision if rev is None else rev,args);r=self.e.handle(uid,q)[0];return q,r
    def test_wait_private_hands_and_legal_masks(self):
        _,r=self.call('a');s=r[8:];self.assertEqual(len(r),136);self.assertEqual(s[14:18],bytes(4));self.assertEqual(s[52:80],bytes([255])*28)
        self.call('b');t=self.e.tables[0];s0=t.snapshot(0);s1=t.snapshot(1)
        self.assertEqual(s0[52:59],bytes(t.board.hand[0]));self.assertEqual(s1[52:59],bytes(t.board.hand[2]));self.assertEqual(s0[59:80],bytes([255])*21)
        self.assertEqual(s0[88:92],bytes([255])*4);self.assertEqual(s0[100:],bytes(28))
        before=t.snapshot(0);t.board.hand[2].reverse();t.board.bag.reverse();self.assertEqual(t.snapshot(0),before)
    def test_atomic_exact_retry_stale_and_host_setup(self):
        self.call('a');self.call('a',CONFIG,[2,2,0],table=0) # inactive bot P2 rejected
        self.assertEqual(self.e.tables[0].botmask,0)
        _,r=self.call('a',CONFIG,[4,1,0]);self.assertEqual(r[3],0);self.call('a',FILL_START);t=self.e.tables[0]
        while t.board.turn!=0:self.clock.step();self.e.advance()
        op,args=choose_bot(t.board,0)[0];rev=t.revision;q,r=self.call('a',op,args);self.assertEqual(r[3],0);self.assertEqual(self.e.handle('a',q)[0],r);self.assertEqual(t.revision,rev+1)
        _,r=self.call('a',op,args,rev=rev);self.assertEqual(r[3],1)
    def test_complete_mixed_game_rematch_and_leave(self):
        self.call('a',table=4);self.call('a',CONFIG,[2,0,0],table=4);self.call('b',table=4);self.call('a',FILL_START,table=4);t=self.e.tables[4];self.assertEqual(t.botmask,10)
        steps=0
        while t.phase==PLAYING:
            if t.botmask&(1<<t.board.turn):self.clock.step();self.e.advance()
            else:
                uid='a' if t.board.turn==0 else 'b';op,args=choose_bot(t.board,0)[0];_,r=self.call(uid,op,args,table=4);self.assertEqual(r[3],0)
            steps+=1;self.assertLess(steps,85)
        self.assertNotEqual(t.snapshot(0)[88:92],bytes([255])*4);self.call('a',READY,table=4);self.assertEqual(t.phase,WON);self.call('b',READY,table=4);self.assertEqual(t.phase,PLAYING)
        self.call('a',LEAVE,table=4);self.assertEqual(t.phase,LEFT);self.call('b',LEAVE,table=4);self.assertEqual(self.e.tables[4].phase,WAIT)
    def test_expiry_invalid_and_wrong_turn(self):
        self.call('a');self.call('b');t=self.e.tables[0];wrong='b' if t.board.turn==0 else 'a';_,r=self.call(wrong,PASS);self.assertEqual(r[3],1)
        for q in [bytes(12),packet(1,STATE,args=[1]),packet(1,99),packet(1,STATE,8)]:self.clock.step();r=self.e.handle('a',q);self.assertTrue(not r or r[0][3]==1)
        self.clock.now+=181;self.call('c');self.assertEqual(self.e.tables[0].players,[('c',0),None])
if __name__=='__main__':unittest.main()
