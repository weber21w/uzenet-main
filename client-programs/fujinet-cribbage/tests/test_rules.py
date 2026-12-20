import sys,unittest,random,subprocess,itertools,collections,copy
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from cribbage_rules import *
def pad(values,n):return list(values)+[255]*(n-len(values))
def packed(b):return bytes([*sum(b.hand,[]),*sum(b.keep,[]),*b.crib,*b.deck,*b.discard,*b.played,*pad(b.seq,8),len(b.seq),b.total,b.passed,b.last,*pad(b.history,8),*pad(b.owners,8),len(b.history),*b.score,*b.rear,b.phase,b.dealer,b.turn,b.cut,b.winner,b.round&255,b.round>>8,b.stage,*b.event,*b.shown])
def record(b,op,args):return bytes([op])+packed(b)+bytes(args)+bytes(6-len(args))
def packet(seq,op=1,table=0,rev=0,args=(),slot=0):return bytes([18,seq&255,slot,op,table,rev&255,rev>>8,len(args),*args,*([0]*(3-len(args))),0])
def native(records):
    exe=ROOT/'default/rules-check.exe';src=ROOT/'tests/rules_check.c'
    if not exe.exists() or exe.stat().st_mtime<max(src.stat().st_mtime,(ROOT/'rules.h').stat().st_mtime):subprocess.run(['C:/mingw32/bin/gcc.exe','-O2','-std=c99',str(src),'-o',str(exe)],check=True)
    data=subprocess.run([str(exe)],input=b''.join(records),stdout=subprocess.PIPE,check=True).stdout;assert len(data)==138*len(records);return [data[i:i+138] for i in range(0,len(data),138)]
def oracle(h,cut,crib):
    cards=h+[cut];counts=collections.Counter(rank(c) for c in cards);fifteens=2*sum(sum(map(value,comb))==15 for n in range(1,6) for comb in itertools.combinations(cards,n));pairs=sum(n*(n-1) for n in counts.values());runs=0
    for length in range(5,2,-1):
        for start in range(1,15-length):
            n=1
            for r in range(start,start+length):n*=counts[r]
            runs+=length*n
        if runs:break
    flush=0
    if len({c//13 for c in h})==1:flush=5 if cut//13==h[0]//13 else 0 if crib else 4
    nobs=sum(rank(c)==11 and c//13==cut//13 for c in h);return [fifteens,pairs,runs,flush,nobs]
class RulesTests(unittest.TestCase):
    def test_counting_oracle_29_and_crib_flush(self):
        self.assertEqual(count([4,17,30,49],43),(29,[16,12,0,0,1]));h=[0,2,6,11];self.assertEqual(count(h,21)[1][3],4);self.assertEqual(count(h,21,True)[1][3],0)
        rng=random.Random(29);records=[];expected=[];b=Board()
        for _ in range(800):
            cards=rng.sample(range(52),5);crib=rng.randrange(2);want=oracle(cards[:4],cards[4],crib);self.assertEqual(count(cards[:4],cards[4],crib),(sum(want),want));records.append(record(b,1,[*cards,crib]));expected.append(want)
        for out,want in zip(native(records),expected):self.assertEqual(out[128],sum(want));self.assertEqual(list(out[131:136]),want)
    def test_pegging_pairs_runs_and_31(self):
        cases=[([4,17,30],15,[2,6,0]),([4,17,30,43],20,[0,12,0]),([2,0,1],6,[0,0,3]),([3,0,2,1],10,[0,0,4]),([9,22,35,0],31,[2,0,0]),([2,0,1,2],9,[0,0,3])];records=[]
        for seq,total,parts in cases:b=Board();b.seq=seq;b.total=total;self.assertEqual(peg_points(seq,total),parts);records.append(record(b,11,[]))
        for out,(_,_,want) in zip(native(records),cases):self.assertEqual(list(out[131:134]),want)
    def test_go_last_card_and_no_double_31(self):
        b=Board();b.phase=2;b.keep=[[9,0,1,2],[22,13,14,15]];b.played=[14,14];b.turn=0;b.seq=[35,49];b.total=20;b.history=[35,49];b.owners=[0,1];b.last=1
        b.play(0,0);self.assertEqual(b.turn,1);b.go(1);self.assertEqual((b.score,b.total,b.phase),([1,0],0,2));self.assertEqual(b.turn,1);b.play(1,0);self.assertEqual((b.score,b.phase),([1,1],3))
        b=Board();b.phase=2;b.keep=[[0,1,2,3],[13,14,15,16]];b.played=[14,15];b.turn=0;b.seq=[9,22,35];b.total=30;b.history=[9,22,35];b.owners=[0,1,0];b.last=0;b.play(0,0);self.assertEqual((b.score[0],b.phase,b.total),(2,3,0))
    def test_instant_win_and_counting_order(self):
        b=Board();b.keep=[[4,17,30,49],[0,1,2,3]];b.crib=[5,6,7,8];b.cut=43;b.dealer=0;b.phase=3;b.shown=[2,29,10];b.stage=0;b.score=[120,120];b.next();self.assertEqual((b.winner,b.score,b.phase),(1,[120,121],5))
        b=Board();b.phase=1;b.score=[119,0];b.deck[12]=10;b.discard_cards(0,0,1);b.discard_cards(1,0,1);self.assertEqual((b.phase,b.winner),(5,0))
    def test_full_match_native_and_bot_parity(self):
        records=[];checks=[];b=Board(197);records.append(record(b,0,[0,197,0]));checks.append(('game',packed(b)));steps=0
        while b.phase!=5:
            if b.phase==1:
                p=0 if not b.discard[0] else 1;level=p+1;args=bot_discard(b,p,level);records.append(record(b,9,[p,level]));checks.append(('discard',args));records.append(record(b,12,[p,level]));checks.append(('discard',args));records.append(record(b,2,[p,*args]));b.discard_cards(p,*args)
            elif b.phase==2:
                level=b.turn+1;op,args=bot_peg(b,level);records.append(record(b,10,[level]));checks.append(('peg',(op,args)));records.append(record(b,op,[b.turn,*args]));b.play(b.turn,args[0]) if op==PLAY else b.go(b.turn)
            else:records.append(record(b,4,[0,b.seed&255,b.seed>>8]));b.next()
            checks.append(('game',packed(b)));steps+=1;self.assertLess(steps,600)
        for out,(kind,want) in zip(native(records),checks):
            if kind=='game':self.assertEqual(out[:128],want)
            elif kind=='discard':self.assertEqual(list(out[129:131]),want)
            else:self.assertEqual(out[128],want[0]);self.assertEqual([out[129]] if want[0]==PLAY else [],want[1])
        print('Complete 121-point match:',steps,'actions;',b.round,'deals; scores',b.score)
    def test_bots_cannot_use_hidden_hands(self):
        b=Board();other=copy.deepcopy(b);other.hand[1].reverse();other.deck.reverse();other.crib=[50,51,48,47]
        for level in range(3):self.assertEqual(bot_discard(b,0,level),bot_discard(other,0,level))
if __name__=='__main__':unittest.main()
