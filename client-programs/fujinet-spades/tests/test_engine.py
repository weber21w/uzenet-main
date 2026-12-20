import sys,unittest,random
from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from spades_engine import *
from test_rules import packet,packed
class Clock:
    def __init__(self):self.now=0
    def __call__(self):return self.now
    def step(self):self.now+=1
class EngineTests(unittest.TestCase):
    def setUp(self):self.clock=Clock();self.e=SpadesEngine(clock=self.clock,rng=random.Random(197));self.seq=0
    def call(self,uid,op=STATE,args=(),rev=None):
        self.clock.step();self.seq+=1;t=self.e.tables[0];q=packet(self.seq,op,rev=t.revision if rev is None else rev,args=args);r=self.e.handle(uid,q)[0];return q,r
    def four(self):
        for p in range(4):self.call(str(p))
        return self.e.tables[0]
    def test_private_hands_and_atomic_retry(self):
        self.call('0');self.assertEqual(self.e.tables[0].snapshot(0)[60:73],bytes([255])*13);self.call('1');self.call('2');self.call('3');t=self.e.tables[0];s=t.snapshot(0);self.assertEqual(s[60:73],bytes(t.board.hand[0]));self.assertEqual(len(s),192)
        before=t.snapshot(0)
        for p in range(1,4):t.board.hand[p].reverse()
        t.board.deck.reverse();self.assertEqual(t.snapshot(0),before)
        p=t.board.turn;rev=t.revision;q,r=self.call(str(p),BID,[3]);self.assertEqual(r[3],0);self.assertEqual(self.e.handle(str(p),q)[0],r);self.assertEqual(t.revision,rev+1);_,r=self.call(str(t.board.turn),BID,[3],rev=rev);self.assertEqual(r[3],1)
        before=packed(t.board);_,r=self.call(str(t.board.turn),BID,[14]);self.assertEqual(r[3],1);self.assertEqual(packed(t.board),before)
    def test_four_human_round_votes_and_rotation(self):
        t=self.four();dealer=t.board.dealer
        while t.phase in (BIDDING,PLAYING):
            b=t.board;p=b.turn;_,r=self.call(str(p),BID if t.phase==BIDDING else PLAY,[bot_bid(b,p,1) if t.phase==BIDDING else bot_play(b,1)]);self.assertEqual(r[3],0)
        self.assertEqual(t.phase,ROUND);self.assertEqual(sum(t.board.tricks),13);self.assertEqual(len(t.board.history),52);scores=t.board.score[:]
        for p in range(3):self.call(str(p),NEXT);self.assertEqual(t.phase,ROUND)
        self.call('3',NEXT);self.assertEqual((t.phase,t.board.round,t.board.dealer,t.board.score),(BIDDING,2,(dealer+1)%4,scores))
    def test_mixed_bot_full_match_rematch_leave(self):
        self.call('a');self.call('a',CONFIG,[2,0,0]);self.call('b');self.call('a',FILL_START);t=self.e.tables[0];self.assertEqual((t.botmask,t.human_mask()),(10,5));steps=0
        while t.phase!=WON:
            b=t.board
            if t.phase==ROUND:self.call('a',NEXT);self.call('b',NEXT)
            elif t.botmask&(1<<b.turn):self.clock.step();self.e.advance()
            else:
                uid='a' if b.turn==0 else 'b';_,r=self.call(uid,BID if t.phase==BIDDING else PLAY,[bot_bid(b,b.turn,1) if t.phase==BIDDING else bot_play(b,1)]);self.assertEqual(r[3],0)
            steps+=1;self.assertLess(steps,4000)
        self.assertGreaterEqual(max(t.board.score),500);self.call('a',NEXT);self.assertEqual(t.phase,WON);self.call('b',NEXT);self.assertEqual((t.phase,t.board.score,t.botmask),(BIDDING,[0,0],10));self.call('a',LEAVE);self.assertEqual(t.phase,LEFT);self.call('b',LEAVE);self.assertEqual(self.e.tables[0].phase,WAIT)
    def test_expiry_and_locked_human(self):
        self.call('a');_,r=self.call('a',CONFIG,[1,1,1]);self.assertEqual(r[3],1);self.clock.now+=181;self.call('c');self.assertEqual(self.e.tables[0].players,[('c',0),None,None,None])
if __name__=='__main__':unittest.main()
