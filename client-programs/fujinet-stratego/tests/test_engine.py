import sys,unittest,random
from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from stratego_engine import *
from stratego_rules import owner
from test_rules import packet
class Clock:
    def __init__(self):self.now=0
    def __call__(self):return self.now
    def step(self):self.now+=1
class EngineTests(unittest.TestCase):
    def setUp(self):self.clock=Clock();self.e=StrategoEngine(clock=self.clock,rng=random.Random(197));self.seq=0
    def call(self,uid,op=STATE,args=(),table=0,rev=None):
        self.clock.step();self.seq+=1;t=self.e.tables[table];q=packet(self.seq,op,table,t.revision if rev is None else rev,args);r=self.e.handle(uid,q)[0];return q,r
    def test_setup_secrecy_locked_ready_and_retry(self):
        _,r=self.call('a');self.assertEqual(len(r),168);self.assertEqual(r[22:122],bytes(100));self.call('b');t=self.e.tables[0]
        s=t.snapshot(0);self.assertEqual(s[0],SETUP);self.assertTrue(all(v&15==15 for v in s[14:54]));self.assertEqual(s[74:114],bytes(t.board.board[60:100]))
        before=t.snapshot(0);hidden=t.board.board[:40];t.board.board[:40]=hidden[::-1];self.assertEqual(t.snapshot(0),before)
        q,r=self.call('a',SWAP,[60,99]);self.assertEqual(r[3],0);rev=t.revision;self.assertEqual(self.e.handle('a',q)[0],r);self.assertEqual(t.revision,rev)
        self.call('a',READY);_,r=self.call('a',RANDOMIZE);self.assertEqual(r[3],1);_,r=self.call('a',SWAP,[60,99]);self.assertEqual(r[3],1);self.call('b',READY);self.assertEqual(t.phase,PLAYING)
    def test_bot_host_full_game_rematch_and_expiry(self):
        self.call('a');self.call('a',CONFIG,[2,0,0]);self.call('a',FILL_START);t=self.e.tables[0];self.assertEqual((t.phase,t.board.ready),(SETUP,2));self.call('a',READY)
        count=0
        while t.phase==PLAYING:
            if t.board.turn==1:self.clock.step();self.e.advance()
            else:
                args,_=choose_bot(t.board,1,197);_,r=self.call('a',MOVE,args);self.assertEqual(r[3],0)
            count+=1;self.assertLess(count,1200)
        self.assertEqual(t.phase,WON);s=t.snapshot(0);self.assertFalse(any(v and v&15==15 for v in s[14:114]));self.call('a',READY);self.assertEqual(t.phase,SETUP);self.assertEqual(t.board.ready,2)
        self.clock.now+=181;self.call('c');self.assertEqual(self.e.tables[0].players,[('c',0),None])
    def test_stale_wrong_seat_and_leave(self):
        self.call('a');self.call('b');t=self.e.tables[0];rev=t.revision;self.call('a',RANDOMIZE);_,r=self.call('b',READY,rev=rev);self.assertEqual(r[3],1)
        self.call('a',READY);self.call('b',READY);_,r=self.call('b',MOVE,[0,10]);self.assertEqual(r[3],1)
        self.call('b',LEAVE);self.assertEqual(t.phase,LEFT);self.call('a',LEAVE);self.assertEqual(self.e.tables[0].phase,WAIT)
    def test_scout_and_combat_public_reveals(self):
        self.call('a');self.call('b');t=self.e.tables[0];b=t.board;b.board=[0]*100;b.board[60]=2;b.board[9]=18;b.board[90]=12;b.board[0]=28;b.phase=t.phase=PLAYING
        self.call('a',MOVE,[60,10]);self.assertEqual(t.snapshot(1)[24]&15,2)
        b.turn=0;b.board[60]=3;b.board[50]=27;self.call('a',MOVE,[60,50]);s=t.snapshot(1);self.assertEqual(s[64]&15,3);self.assertEqual(list(s[122:126]),[3,11,1,0])
if __name__=='__main__':unittest.main()
