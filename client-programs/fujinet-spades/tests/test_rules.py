import sys,unittest,random,subprocess,struct,copy
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from spades_rules import *
def pad(v,n):return list(v)+[255]*(n-len(v))
def packed(b):return bytes([*[c for h in b.hand for c in pad(h,13)],*map(len,b.hand),*b.bids,*b.tricks,*b.deck,*pad(b.trick,4),*pad(b.owners,4),len(b.trick),*pad(b.last,4),*pad(b.last_owners,4),b.last_winner,*pad(b.history,52),*pad(b.hist_owners,52),len(b.history),*b.voids])+struct.pack('<hhhh',*b.score,*b.delta)+bytes([*b.bags,b.phase,b.dealer,b.turn,b.leader,b.broken,b.trick_no,b.winner,b.round&255,b.round>>8])
def record(b,op,args):return bytes([op])+packed(b)+bytes(args)+bytes(3-len(args))
def packet(seq,op=1,table=0,rev=0,args=(),slot=0):return bytes([19,seq&255,slot,op,table,rev&255,rev>>8,len(args),*args,*([0]*(3-len(args))),0])
def native(records):
    exe=ROOT/'default/rules-check.exe';src=ROOT/'tests/rules_check.c'
    if not exe.exists() or exe.stat().st_mtime<max(src.stat().st_mtime,(ROOT/'rules.h').stat().st_mtime):subprocess.run(['C:/mingw32/bin/gcc.exe','-O2','-std=c99',str(src),'-o',str(exe)],check=True)
    data=subprocess.run([str(exe)],input=b''.join(records),stdout=subprocess.PIPE,check=True).stdout;assert len(data)==266*len(records);return [data[i:i+266] for i in range(0,len(data),266)]
class RulesTests(unittest.TestCase):
    def test_deal_and_ace_rank(self):
        self.assertEqual((rank(0),rank(12),rank(39)),(14,13,14));records=[];expected=[]
        for seed in (0,1,197,65535):b=Board(seed);self.assertEqual(sorted(sum(b.hand,[])),list(range(52)));records.append(record(b,0,[0,seed&255,seed>>8]));expected.append(packed(b))
        for out,want in zip(native(records),expected):self.assertEqual(out[:262],want)
    def test_follow_suit_spades_break_and_trick_winner(self):
        b=Board();b.phase=2;b.turn=0;b.hand[0]=[0,9,39];b.trick=[2];b.owners=[1];self.assertTrue(b.legal(0,0));self.assertFalse(b.legal(0,39));b.trick=[];b.owners=[];self.assertFalse(b.legal(0,39));b.hand[0]=[39];self.assertTrue(b.legal(0,39));b.play(0,39);self.assertEqual(b.broken,1)
        self.assertEqual(trick_winner([12,0,39,51]),2);self.assertEqual(trick_winner([1,13,25,2]),3)
        b=Board();b.phase=2;b.turn=0;b.trick=[13];b.owners=[1];b.hand[0]=[39];b.play(0,39);self.assertTrue(b.voids[0]&2)
    def test_nil_contract_bags_and_tied_target(self):
        cases=[([3,4,2,1],[4,3,2,4],[0,0],[0,0],[51,52],[1,2]),([4,2,3,4],[2,5,3,3],[0,0],[0,0],[-70,62],[0,2]),([0,4,5,3],[0,3,6,4],[0,0],[0,0],[151,70],[1,0]),([0,4,5,3],[2,3,4,4],[0,0],[0,0],[-148,70],[2,0]),([3,4,2,1],[4,3,2,4],[9,8],[0,0],[-49,-48],[0,0])];records=[];wants=[]
        for bids,tricks,bags,scores,delta,newbags in cases:
            b=Board();b.bids=bids;b.tricks=tricks;b.bags=bags;b.score=scores;records.append(record(b,6,[]));b.finish();self.assertEqual(b.delta,delta);self.assertEqual(b.bags,newbags);wants.append(packed(b))
        for out,want in zip(native(records),wants):self.assertEqual(out[:262],want)
        b=Board();b.bids=[3,3,3,3];b.tricks=[3,3,3,4];b.score=[440,439];b.finish();self.assertEqual((b.score,b.phase),([500,500],4));b.score=[440,440];b.finish();self.assertEqual((b.score,b.phase,b.winner),([500,501],5,1))
    def test_full_native_match_bots_and_card_conservation(self):
        b=Board(197);records=[];checks=[];rng=random.Random(19);steps=0
        while b.phase!=5:
            if b.phase==1:
                p=b.turn;level=p%3;bid=bot_bid(b,p,level);records.append(record(b,9,[p,level]));checks.append(('bot',bid));records.append(record(b,2,[p,bid]));b.bid(p,bid)
            elif b.phase==2:
                p=b.turn;level=p%3;c=bot_play(b,level);records.append(record(b,10,[level]));checks.append(('bot',c))
                for _ in range(3):
                    test=rng.randrange(52);records.append(record(b,1,[p,test]));checks.append(('legal',b.legal(p,test)))
                records.append(record(b,3,[p,c]));b.play(p,c);self.assertEqual(sorted(sum(b.hand,[])+b.history),list(range(52)))
            else:records.append(record(b,4,[0,b.seed&255,b.seed>>8]));b.next()
            checks.append(('game',packed(b)));steps+=1;self.assertLess(steps,6000)
        for out,(kind,want) in zip(native(records),checks):
            if kind=='game':self.assertEqual(out[:262],want)
            elif kind=='legal':self.assertEqual(bool(out[262]),want)
            else:self.assertEqual(out[263],want)
        print('Full 500-point match:',steps,'actions,',b.round,'deals, scores',b.score)
    def test_bot_hidden_hand_invariance(self):
        b=Board();other=copy.deepcopy(b)
        for p in range(1,4):other.hand[p].reverse()
        other.deck.reverse()
        for level in range(3):self.assertEqual(bot_bid(b,0,level),bot_bid(other,0,level))
        for p in (1,2,3,0):b.bid(p,3)
        other=copy.deepcopy(b)
        for p in range(4):
            if p!=b.turn:other.hand[p].reverse()
        other.deck.reverse()
        for level in range(3):self.assertEqual(bot_play(b,level),bot_play(other,level))
if __name__=='__main__':unittest.main()
