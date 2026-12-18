import sys,unittest,random,copy
from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from cribbage_engine import *
from test_rules import packet,packed
class Clock:
    def __init__(self):self.now=0
    def __call__(self):return self.now
    def step(self):self.now+=1
class EngineTests(unittest.TestCase):
    def setUp(self):self.clock=Clock();self.e=CribbageEngine(clock=self.clock,rng=random.Random(197));self.seq=0
    def call(self,uid,op=STATE,args=(),rev=None):
        self.clock.step();self.seq+=1;t=self.e.tables[0];q=packet(self.seq,op,rev=t.revision if rev is None else rev,args=args);r=self.e.handle(uid,q)[0];return q,r
    def test_private_hands_crib_and_sorted_index_privacy(self):
        _,r=self.call('a');self.assertEqual(len(r),136);self.assertEqual(r[37:55],bytes([255])*18);self.call('b');t=self.e.tables[0];s=t.snapshot(0);self.assertEqual(s[29:35],bytes(t.board.hand[0]));self.assertEqual(s[39:47],bytes([255])*8)
        self.call('a',DISCARD,[0,1]);self.call('b',DISCARD,[0,1]);s=t.snapshot(0);self.assertEqual(s[39:47],bytes([255])*8);self.assertEqual(s[22],t.board.cut)
        before=t.snapshot(0);t.board.keep[1].reverse();t.board.hand[1].reverse();t.board.crib.reverse();t.board.deck.reverse();self.assertEqual(t.snapshot(0),before)
        t.board.played[1]=1;a=t.snapshot(0);t.board.played[1]=8;self.assertEqual(t.snapshot(0),a)
    def test_retry_stale_and_invalid_are_atomic(self):
        self.call('a');self.call('b');t=self.e.tables[0];before=packed(t.board);_,r=self.call('a',DISCARD,[0,0]);self.assertEqual(r[3],1);self.assertEqual(packed(t.board),before)
        rev=t.revision;q,r=self.call('a',DISCARD,[0,1]);self.assertEqual(r[3],0);self.assertEqual(self.e.handle('a',q)[0],r);self.assertEqual(t.revision,rev+1);_,r=self.call('b',DISCARD,[0,1],rev=rev);self.assertEqual(r[3],1)
    def test_show_votes_count_in_order_and_full_match(self):
        self.call('a');self.call('b');t=self.e.tables[0];steps=0
        while t.phase!=WON:
            b=t.board
            if t.phase==DISCARDING:
                p=0 if not b.discard[0] else 1;_,r=self.call('a' if p==0 else 'b',DISCARD,bot_discard(b,p,1))
            elif t.phase==PEGGING:
                p=b.turn;op,args=bot_peg(b,1);_,r=self.call('a' if p==0 else 'b',op,args)
            else:
                phase,stage=t.phase,b.stage;self.call('a',NEXT);self.assertEqual((t.phase,b.stage),(phase,stage));_,r=self.call('b',NEXT)
            self.assertEqual(r[3],0);steps+=1;self.assertLess(steps,700)
        self.assertIn(121,t.board.score);self.call('a',NEXT);self.assertEqual(t.phase,WON);self.call('b',NEXT);self.assertEqual((t.phase,t.board.round,t.board.score),(DISCARDING,1,[0,0]))
    def test_bots_and_expiry_leave(self):
        self.call('a');self.call('a',CONFIG,[2,0,0]);self.call('a',FILL_START);t=self.e.tables[0];self.clock.step();self.e.advance();self.assertTrue(t.board.discard[1]);self.call('a',DISCARD,[0,1]);self.assertIn(t.phase,(PEGGING,WON));self.call('a',LEAVE);self.assertEqual(self.e.tables[0].phase,WAIT)
        self.call('a');self.call('b');self.clock.now+=181;self.call('c');self.assertEqual(self.e.tables[0].players,[('c',0),None])
if __name__=='__main__':unittest.main()
