import copy
from pathlib import Path
import random
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from bridge_engine import *

class ScoringTests(unittest.TestCase):
    def test_reference_scores(self):
        # level, strain CDHSN, double 0/1/2, vulnerable, actual, expected total
        cases=[(4,3,0,False,10,420),(4,3,0,True,10,620),(3,4,0,False,9,400),
               (3,4,0,True,9,600),(2,2,0,False,10,170),(2,2,1,False,8,470),
               (2,2,1,True,9,870),(1,4,2,False,7,560),(1,4,2,False,9,960),
               (6,4,0,True,12,1440),(7,4,0,False,13,1520),
               (4,3,1,True,7,800),(4,3,1,False,7,500),(4,3,2,False,6,1600),
               (1,0,0,False,4,150)]
        for level,strain,doubling,vul,tricks,total in cases:
            s=score_contract(level,strain,doubling,vul,tricks)
            self.assertEqual(s['total'],total,(level,strain,doubling,vul,tricks,s))
            self.assertEqual(sum(n for k,n in s.items() if k!='total'),total)
    def test_all_undertrick_penalties(self):
        for under in range(1,14):
            for vul in (False,True):
                doubled=(200+300*(under-1)) if vul else sum((100,200,200)[i] if i<3 else 300 for i in range(under))
                for d in range(3):
                    expected=under*(100 if vul else 50) if d==0 else doubled*(2 if d==2 else 1)
                    self.assertEqual(score_contract(7,4,d,vul,13-under)['penalty'],expected)

class RulesTests(unittest.TestCase):
    def table(self,seed=1):
        t=Table();t.players=[('human',p) for p in range(4)];t.deal(random.Random(seed),True);return t
    def test_auction_doubles_first_strain_and_dummy(self):
        t=self.table()
        for p,code in ((0,3),(1,4),(2,8),(3,DOUBLE),(0,REDOUBLE),(1,PASS),(2,PASS),(3,PASS)):
            t.call(p,code)
        self.assertEqual((t.phase,t.bid,t.doubling,t.declarer,t.dummy,t.turn),(PLAYING,8,2,0,2,1))
        self.assertFalse(t.exposed)
        for p in range(4):self.assertEqual(t.snapshot(p)[78:92],bytes([0])+bytes([255]*13))
        card=t.legal_cards(1)[0];t.play(1,card)
        self.assertTrue(t.exposed);self.assertEqual(t.turn,2);self.assertEqual(t.actor(),0)
        dummy_card=t.legal_cards(2)[0]
        before=copy.deepcopy(t.__dict__)
        with self.assertRaises(ValueError):t.play(2,dummy_card)
        self.assertEqual(t.__dict__,before)
        self.assertEqual(t.snapshot(0)[79:92],bytes(t.hands[2]))
        self.assertEqual(t.snapshot(1)[94:96],bytes(2))
        self.assertNotEqual(t.snapshot(0)[94:96],bytes(2))
        t.play(0,dummy_card);self.assertNotIn(dummy_card,t.hands[2])
    def test_illegal_auction_is_atomic_and_new_bid_resets_double(self):
        t=self.table();t.call(0,5)
        self.assertIn(DOUBLE,t.legal_calls(1));self.assertNotIn(REDOUBLE,t.legal_calls(1))
        t.call(1,PASS);self.assertNotIn(DOUBLE,t.legal_calls(2));t.call(2,PASS);t.call(3,DOUBLE)
        self.assertIn(REDOUBLE,t.legal_calls(0));t.call(0,6);self.assertEqual(t.doubling,0)
        before=copy.deepcopy(t.__dict__)
        for p,code in ((1,5),(0,7),(1,REDOUBLE)):
            with self.assertRaises(ValueError):t.call(p,code)
            self.assertEqual(t.__dict__,before)
    def test_four_passouts_vulnerability_dealer_and_tied_match(self):
        t=self.table()
        for board in range(1,5):
            self.assertEqual((t.board,t.dealer,t.vulnerability),(board,board-1,(0,1,2,3)[board-1]))
            for _ in range(4):t.call(t.turn,PASS)
            self.assertTrue(t.passed_out);self.assertEqual(t.scores,[0,0])
            self.assertEqual(t.phase,MATCH_OVER if board==4 else DEAL_OVER)
            if board<4:t.deal(random.Random(board))
        self.assertEqual(t.winners,3)
    def test_trump_beats_lead_and_no_trump_does_not(self):
        for strain,winner in ((2,2),(4,1)):
            t=self.table();t.phase=PLAYING;t.bid=1+strain;t.declarer=0;t.dummy=2;t.turn=0
            t.hands=[[0],[12],[26],[51]]
            for seat,card in enumerate((0,12,26,51)):
                t.play(0 if seat==2 else seat,card)
            self.assertEqual(t.last_winner,winner);self.assertEqual(t.tricks[winner%2],1)
    def test_200_random_deals_conservation_follow_suit_and_independent_winner(self):
        rng=random.Random(23)
        for seed in range(200):
            t=self.table(seed);played=[]
            # Include varied contracts/doubles and auctions with competing partnerships.
            for _ in range(rng.randrange(1,12)):
                if t.phase!=AUCTION:break
                t.call(t.turn,rng.choice(t.legal_calls(t.turn)))
            while t.phase==AUCTION:t.call(t.turn,PASS)
            if t.passed_out:continue
            for _ in range(52):
                hand=t.turn;legal=t.legal_cards(hand);self.assertTrue(legal)
                if t.trick:
                    follow=[c for c in t.hands[hand] if c//13==t.trick[0][1]//13]
                    if follow:self.assertEqual(legal,follow)
                card=rng.choice(legal);full=t.trick+[(hand,card)]
                t.play(t.actor(),card);played.append(card)
                self.assertEqual(sorted(sum(t.hands,[])+played),list(range(52)))
                if len(full)==4:
                    trump=(t.bid-1)%5;lead=full[0][1]//13
                    candidates=[(p,c) for p,c in full if c//13==trump] or [(p,c) for p,c in full if c//13==lead]
                    expected=sorted(candidates,key=lambda pair:pair[1]%13)[-1][0]
                    self.assertEqual(t.last_winner,expected)
            self.assertEqual(sum(t.tricks),13);self.assertEqual(t.phase,DEAL_OVER)
            self.assertEqual(t.scores,t.awards)
    def test_long_auction_paging(self):
        t=self.table()
        for bid in range(1,36):
            t.call(t.turn,bid);t.call(t.turn,DOUBLE);t.call(t.turn,REDOUBLE)
            if bid<35:t.call(t.turn,PASS);t.call(t.turn,PASS)
        for _ in range(3):t.call(t.turn,PASS)
        recovered=[];pages=(len(t.auction)+7)//8
        for page in range(pages):
            s=t.snapshot(0,page);self.assertEqual(s[103],page)
            recovered=list(zip(s[105:105+s[104]*2:2],s[106:106+s[104]*2:2]))+recovered
        self.assertEqual(recovered,t.auction);self.assertEqual(t.snapshot(0,39)[103],pages-1)

class ProtocolTests(unittest.TestCase):
    def setUp(self):self.now=1.;self.seq=0;self.server=BridgeEngine(lambda:self.now,random.Random(9))
    def call(self,p,op=STATE,args=(),revision=None,ok=True):
        self.now+=.3;self.seq=(self.seq+1)%256;t=self.server.tables[0]
        if revision is None:revision=t.revision
        packet=bytes([12,self.seq,0,op,0,revision&255,revision>>8,len(args)])+bytes(args)+bytes(3-len(args))+bytes(1)
        reply=self.server.handle(p,packet)[0];self.assertEqual(reply[:4],bytes([12,self.seq,0,0 if ok else 1]))
        self.assertEqual(reply[4:8],bytes([0,0,len(reply)-8,0]));return reply[8:],packet,reply
    def test_private_hands_retry_and_full_four_deal_match(self):
        for p in range(4):self.call(p)
        t=self.server.tables[0]
        for p in range(4):
            s=self.call(p)[0];self.assertEqual(list(s[65:78]),t.hands[p]);self.assertEqual(s[78:92],bytes([0])+bytes([255]*13))
        before=copy.deepcopy(t.__dict__);self.call(1,CALL,[1],ok=False);self.assertEqual(t.__dict__,before)
        self.call(0,CALL,[5],revision=(t.revision-1)&65535,ok=False)
        _,packet,reply=self.call(0,CALL,[5]);revision=t.revision;self.now+=.3
        self.assertEqual(self.server.handle(0,packet),[reply]);self.assertEqual(t.revision,revision)
        for _ in range(1000):
            if t.phase==AUCTION:self.call(t.turn,CALL,[PASS if t.bid else 5])
            elif t.phase==PLAYING:self.call(t.actor(),PLAY_CARD,[t.legal_cards(t.turn)[0]])
            elif t.phase==DEAL_OVER:
                for p in range(4):self.call(p,READY)
            else:break
        self.assertEqual(t.phase,MATCH_OVER);self.assertEqual(t.board,4)
        self.assertEqual([sum(scores[p] for scores in t.history) for p in range(2)],t.scores)
        for p in range(4):self.call(p,READY)
        self.assertEqual((t.phase,t.board,t.scores),(AUCTION,1,[0,0]))
        self.call(1,LEAVE);self.assertEqual(t.phase,LEFT)

if __name__=='__main__':unittest.main()
