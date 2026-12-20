import copy
from pathlib import Path
import random
import struct
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from hearts_engine import *


class RulesTests(unittest.TestCase):
    def table(self):
        t=Table();t.players=[('human',p) for p in range(4)];t.deal(random.Random(13),True);return t
    def test_passing_cycles_and_card_conservation(self):
        t=self.table()
        for direction,offset in enumerate((1,3,2,0)):
            if direction:t.deal(random.Random(17+direction))
            self.assertEqual(t.direction,direction)
            before=copy.deepcopy(t.hands)
            if direction!=3:
                selections=[h[:3] for h in before]
                for p in range(4):
                    t.pass_cards(p,selections[p])
                    if p<3:self.assertEqual(t.hands,before)
                for p in range(4):
                    self.assertEqual(set(t.hands[p]),set(before[p][3:]+selections[(p-offset)%4]))
            self.assertEqual(t.phase,PLAYING)
            self.assertEqual(sorted(sum(t.hands,[])),list(range(52)))
            self.assertEqual(t.legal(t.turn),[0])
    def test_follow_suit_first_trick_and_breaking(self):
        t=self.table();t.phase=PLAYING;t.turn=0;t.trick=[];t.tricks=0
        t.hands[0]=[0,10,26,49];self.assertEqual(t.legal(0),[0]);t.play(0,0)
        t.hands[1]=[1,14,26,49];self.assertEqual(t.legal(1),[1])
        with self.assertRaises(ValueError):t.play(1,49)
        t.hands[1]=[14,26,49];self.assertEqual(t.legal(1),[14])
        t.hands[1]=[26,49];self.assertEqual(t.legal(1),[26,49])
        t.trick=[];t.turn=1;t.tricks=1;t.hands[1]=[14,26,49]
        self.assertEqual(t.legal(1),[14,49])
        t.hands[1]=[26,27];self.assertEqual(t.legal(1),[26,27]);t.play(1,26);self.assertTrue(t.broken)
        # Queen alone does not break hearts in this ruleset.
        t.broken=False;t.trick=[(0,13)];t.turn=1;t.hands[1]=[49];t.play(1,49);self.assertFalse(t.broken)
    def test_trick_winner_moon_and_match(self):
        t=self.table();t.phase=PLAYING;t.tricks=1;t.turn=0;t.trick=[]
        t.hands=[[39],[49],[51],[26]]
        for p,c in enumerate((39,49,51,26)):t.play(p,c)
        self.assertEqual(t.last_winner,2);self.assertEqual(t.penalties,[0,0,14,0]);self.assertEqual(t.tricks,2)
        t.penalties=[0,26,0,0];t.finish_hand();self.assertEqual(t.scores,[26,0,26,26])
        t.scores=[99,90,90,90];t.penalties=[1,0,0,25];t.finish_hand()
        self.assertEqual(t.phase,MATCH_OVER);self.assertEqual(t.winners,6)
    def test_many_hands_independent_scoring_and_legal_moves(self):
        rng=random.Random(71)
        for hand in range(300):
            t=self.table();t.deal(rng)
            for p in range(4):t.pass_cards(p,rng.sample(t.hands[p],3))
            played=[];captured=[[] for _ in range(4)]
            for n in range(52):
                p=t.turn;legal=t.legal(p);self.assertTrue(legal)
                if t.trick:
                    suit=t.trick[0][1]//13;following=[c for c in t.hands[p] if c//13==suit]
                    if following:self.assertEqual(set(legal),set(following))
                c=rng.choice(legal);trick=t.trick+[(p,c)];t.play(p,c);played.append(c)
                if len(trick)==4:
                    lead=trick[0][1]//13
                    winner=sorted((rank%13,who) for who,rank in trick if rank//13==lead)[-1][1]
                    self.assertEqual(t.last_winner,winner);captured[winner].extend(c for _,c in trick)
            self.assertEqual(sorted(played),list(range(52)))
            expected=[sum(1 if 26<=c<=38 else 13 if c==49 else 0 for c in cards) for cards in captured]
            self.assertEqual(sum(expected),26);self.assertEqual(t.penalties,expected)
            if 26 in expected:expected=[0 if p==expected.index(26) else 26 for p in range(4)]
            self.assertEqual(t.scores,expected);self.assertEqual(t.phase,HAND_OVER)


class ProtocolTests(unittest.TestCase):
    def setUp(self):self.now=1.;self.seq=0;self.server=HeartsEngine(lambda:self.now,random.Random(31))
    def call(self,uid,op=STATE,cards=(),table=0,revision=None,seat=0,ok=True):
        self.now+=.3;self.seq=(self.seq+1)%256
        if revision is None:revision=self.server.tables[table].revision
        request=bytes([10,self.seq,seat,op,table,revision&255,revision>>8,len(cards)])+bytes(cards)+bytes(3-len(cards))+bytes(1)
        reply=self.server.handle(uid,request)[0]
        self.assertEqual(reply[:4],bytes([10,self.seq,seat,0 if ok else 1]))
        self.assertEqual(reply[4:8],bytes([0,0,len(reply)-8,0]))
        return reply[8:],request,reply
    def join(self):
        for uid in range(4):self.call(uid)
        return self.server.tables[0]
    def test_private_snapshots_atomic_errors_and_retries(self):
        t=self.join();self.assertEqual(t.phase,PASSING)
        snapshots=[self.call(p)[0] for p in range(4)]
        for p,state in enumerate(snapshots):
            self.assertEqual(len(state),68);self.assertEqual(state[1],p)
            self.assertEqual(list(state[49:62]),t.hands[p]);self.assertEqual(state[64:],bytes([0,255,255,255]))
        before=copy.deepcopy(t.__dict__)
        self.call(0,PASS_CARDS,[t.hands[0][0]]*3,ok=False);self.assertEqual(t.__dict__,before)
        self.call(0,PASS_CARDS,t.hands[0][:3],revision=(t.revision-1)&65535,ok=False)
        _,request,reply=self.call(0,PASS_CARDS,t.hands[0][:3]);revision=t.revision
        self.now+=.3;self.assertEqual(self.server.handle(0,request),[reply]);self.assertEqual(t.revision,revision)
        other=self.call(1)[0];self.assertEqual(other[64:],bytes([0,255,255,255]))
    def test_complete_practice_matches_and_rematch(self):
        self.call(7,table=4);t=self.server.tables[4];matches=0
        for step in range(10000):
            if t.phase==PASSING:self.call(7,PASS_CARDS,t.hands[0][:3],table=4)
            elif t.phase==PLAYING:
                self.assertEqual(t.turn,0);self.call(7,PLAY_CARD,[t.legal(0)[0]],table=4)
            elif t.phase in (HAND_OVER,MATCH_OVER):
                self.assertEqual(sum(t.penalties),26)
                if t.phase==MATCH_OVER:
                    matches+=1
                    if matches==5:break
                self.call(7,READY,table=4)
            else:self.fail('Unexpected phase')
        self.assertEqual(matches,5)
        self.call(7,READY,table=4);self.assertEqual(t.scores,[0]*4);self.assertEqual(t.round,1)
    def test_full_human_match_ready_and_leases(self):
        t=self.join()
        for _ in range(10000):
            if t.phase==PASSING:
                for p in range(4):self.call(p,PASS_CARDS,t.hands[p][:3])
            elif t.phase==PLAYING:self.call(t.turn,PLAY_CARD,[t.legal(t.turn)[0]])
            elif t.phase==HAND_OVER:
                for p in range(4):self.call(p,READY)
            elif t.phase==MATCH_OVER:break
        self.assertEqual(t.phase,MATCH_OVER)
        self.now+=179;self.call(0);self.now+=1;self.call(0)
        self.assertEqual(t.phase,LEFT)
        self.call(0,LEAVE);self.assertEqual(self.server.tables[0].phase,WAIT)
    def test_waiting_departure_and_local_seats(self):
        self.call(99);self.call(99,seat=1);self.call(99,LEAVE)
        self.assertEqual(self.server.tables[0].phase,WAIT)
        self.call(98);self.call(97);self.call(96)
        self.assertEqual(self.server.tables[0].phase,PASSING)
        self.call(98,table=1,ok=False)


if __name__=='__main__':unittest.main()
