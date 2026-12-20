import copy
from pathlib import Path
import random
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from crazy_engine import *

class RulesTests(unittest.TestCase):
    def table(self,seed=1):
        t=Table();t.players=[('p',p) for p in range(4)];t.deal(random.Random(seed),True);return t
    def test_deal_conservation_and_starter(self):
        for seed in range(200):
            t=self.table(seed);self.assertEqual(list(map(len,t.hands)),[5]*4)
            self.assertEqual(len(t.stock),31);self.assertNotEqual(t.discard[0]%13,6)
            self.assertEqual(sorted(sum(t.hands,[])+t.stock+t.discard),list(range(52)))
            self.assertEqual((t.dealer,t.turn),(0,1))
            t.deal(random.Random(seed));self.assertEqual((t.dealer,t.turn),(1,2))
    def test_rank_suit_and_wild_choice_atomicity(self):
        t=self.table();t.turn=0;t.discard=[10];t.suit=0;t.hands[0]=[0,6,23,26,49]
        self.assertEqual(t.legal(0),[0,6,23,49])
        before=copy.deepcopy(t.__dict__)
        for card,suit in ((26,255),(6,255),(0,1)):
            with self.assertRaises(ValueError):t.play(0,card,suit)
            self.assertEqual(t.__dict__,before)
        t.play(0,6,2);self.assertEqual((t.suit,t.turn),(2,1))
        t.hands[1]=[13,19,26,39];self.assertEqual(t.legal(1),[19,26])
    def test_draw_holds_turn_and_pass_requires_empty_stock(self):
        t=self.table();p=t.turn;before=len(t.hands[p]);t.draw(p)
        self.assertEqual(t.turn,p);self.assertEqual(len(t.hands[p]),before+1)
        with self.assertRaises(ValueError):t.pass_turn(p)
        t.stock=[];t.hands=[[15],[16],[17],[18]];t.discard=[0];t.suit=0;t.turn=0
        for p in range(4):t.pass_turn(p)
        self.assertEqual(t.phase,ROUND_OVER);self.assertEqual(t.winner,255);self.assertEqual(t.scores,[0]*4)
    def test_scoring_match_and_last_eight(self):
        self.assertEqual([value(c) for c in (0,6,8,9,10,11,12)],[2,50,10,10,10,10,1])
        t=self.table();t.turn=0;t.hands=[[6],[12],[23],[19]];t.scores[0]=150
        t.play(0,6,3);self.assertEqual(t.scores,[211,0,0,0]);self.assertEqual(t.phase,MATCH_OVER)
        self.assertEqual(t.winners,1);self.assertEqual(t.winner,0)
    def test_500_complete_rounds_keep_every_card_and_legal_move(self):
        rng=random.Random(31)
        for n in range(500):
            t=self.table(n)
            for action in range(200):
                self.assertEqual(sorted(sum(t.hands,[])+t.stock+t.discard),list(range(52)))
                if t.phase!=PLAYING:break
                p=t.turn;top=t.discard[-1]
                expected=[c for c in t.hands[p] if c%13==6 or c//13==t.suit or (top%13!=6 and c%13==top%13)]
                self.assertEqual(t.legal(p),expected)
                if expected:
                    c=rng.choice(expected);t.play(p,c,rng.randrange(4) if c%13==6 else NONE)
                elif t.stock:t.draw(p)
                else:t.pass_turn(p)
            self.assertIn(t.phase,(ROUND_OVER,MATCH_OVER))
            if t.winner!=NONE:
                self.assertEqual(t.hands[t.winner],[])
                expected=sum(50 if c%13==6 else 1 if c%13==12 else min(10,c%13+2) for h in t.hands for c in h)
                self.assertEqual(t.scores[t.winner],expected)

class ProtocolTests(unittest.TestCase):
    def setUp(self):self.now=1.;self.seq=0;self.server=CrazyEngine(lambda:self.now,random.Random(19))
    def call(self,uid,op=STATE,args=(),table=0,revision=None,seat=0,ok=True):
        self.now+=.3;self.seq=(self.seq+1)%256
        if revision is None:revision=self.server.tables[table].revision
        request=bytes([11,self.seq,seat,op,table,revision&255,revision>>8,len(args)])+bytes(args)+bytes(3-len(args))+bytes(1)
        reply=self.server.handle(uid,request)[0]
        self.assertEqual(reply[:4],bytes([11,self.seq,seat,0 if ok else 1]))
        self.assertEqual(reply[4:8],bytes([0,0,len(reply)-8,0]));return reply[8:],request,reply
    def test_private_snapshots_bad_moves_and_cached_draw(self):
        for p in range(4):self.call(p)
        t=self.server.tables[0]
        for p in range(4):
            s=self.call(p)[0];self.assertEqual(len(s),96)
            self.assertEqual(list(s[37:42]),t.hands[p]);self.assertEqual(s[42:89],bytes([255]*47))
        p=t.turn;before=copy.deepcopy(t.__dict__)
        self.call(p,PLAY_CARD,[255,255],ok=False);self.assertEqual(t.__dict__,before)
        self.call(p,DRAW_CARD,revision=(t.revision-1)&65535,ok=False)
        _,request,reply=self.call(p,DRAW_CARD);hand=t.hands[p][:]
        self.now+=.3;self.assertEqual(self.server.handle(p,request),[reply]);self.assertEqual(t.hands[p],hand)
    def test_practice_full_matches_and_lease(self):
        self.call(77,table=4);t=self.server.tables[4];matches=0
        for step in range(10000):
            if t.phase==PLAYING:
                self.assertEqual(t.turn,0);legal=t.legal(0)
                if legal:
                    c=legal[0];self.call(77,PLAY_CARD,[c,0 if c%13==6 else NONE],table=4)
                else:self.call(77,DRAW_CARD if t.stock else PASS_TURN,table=4)
            elif t.phase in (ROUND_OVER,MATCH_OVER):
                if t.phase==MATCH_OVER:
                    matches+=1
                    if matches==5:break
                self.call(77,READY,table=4)
            else:self.fail('Unexpected phase')
        self.assertEqual(matches,5);self.call(77,READY,table=4);self.assertEqual(t.scores,[0]*4)
        self.now+=181;self.call(99);self.assertEqual(self.server.tables[4].players,[None]*4)

if __name__=='__main__':unittest.main()
