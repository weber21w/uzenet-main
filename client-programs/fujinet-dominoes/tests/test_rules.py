import sys,unittest,random,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from dominoes_rules import *
def packed(b):return bytes([*map(len,b.hand),*[t for h in b.hand for t in h+[255]*(28-len(h))],*b.bag,*([0]*(28-len(b.bag))),len(b.bag),*b.chain,*([255]*(28-len(b.chain))),len(b.chain),b.turn,b.mask,b.passes,b.winner,b.starter,b.award,b.opening])
# The C bag retains consumed tiles. Compare only its live prefix.
def same_game(out,b):
    expected=packed(b);assert out[:116]==expected[:116];assert out[116:116+len(b.bag)]==bytes(b.bag);assert out[144:181]==expected[144:181]
def record(b,op,args):return bytes([op])+packed(b)+bytes(args)+bytes(3-len(args))
def packet(seq,op=1,table=0,rev=0,args=(),slot=0):return bytes([16,seq&255,slot,op,table,rev&255,rev>>8,len(args),*args,*([0]*(3-len(args))),0])
def native(records):
    exe=ROOT/'default/rules-check.exe';src=ROOT/'tests/rules_check.c'
    if not exe.exists() or exe.stat().st_mtime<max(src.stat().st_mtime,(ROOT/'rules.h').stat().st_mtime):subprocess.run(['C:/mingw32/bin/gcc.exe','-O2','-std=c99',str(src),'-o',str(exe)],check=True)
    data=subprocess.run([str(exe)],input=b''.join(records),stdout=subprocess.PIPE,check=True).stdout;assert len(data)==185*len(records)
    return [data[i:i+185] for i in range(0,len(data),185)]
class RulesTests(unittest.TestCase):
    def test_native_deal_opening(self):
        records=[];boards=[]
        for n in (2,4):
            for seed in (0,1,197,2026,65535):b=Board(n,seed);records.append(record(b,0,[n,seed&255,seed>>8]));boards.append(b)
        for out,b in zip(native(records),boards):same_game(out,b);self.assertEqual(int.from_bytes(out[182:184],'little'),b.seed);self.assertTrue(b.legal(b.turn,b.opening,0));self.assertEqual(len(set([*b.bag,*sum(b.hand,[])])),28)
    def test_full_games_native_parity_and_conservation(self):
        records=[];checks=[];rng=random.Random(100);turns=0
        for n in (2,4):
            for seed in range(12):
                b=Board(n,seed);steps=0
                while b.winner==NONE:
                    for t in range(28):
                        side=rng.randrange(2);records.append(record(b,1,[b.turn,t,side]));checks.append(('legal',b.legal(b.turn,t,side)))
                    level=steps%3;(op,args),_=choose_bot(b,level);records.append(record(b,9,[level]));checks.append(('bot',(op,args)))
                    records.append(record(b,op,args));b.apply(op,args);checks.append(('game',packed(b)))
                    tiles=[*b.bag,*sum(b.hand,[]),*[t&31 for t in b.chain]];self.assertEqual(sorted(tiles),list(range(28)))
                    self.assertTrue(all(right(a)==left(c) for a,c in zip(b.chain,b.chain[1:])))
                    steps+=1;turns+=1;self.assertLess(steps,85)
        for out,(kind,expected) in zip(native(records),checks):
            if kind=='legal':self.assertEqual(bool(out[181]),expected)
            elif kind=='bot':self.assertEqual((out[181],list(out[182:184]) if out[181]==PLAY else []),expected)
            else:
                self.assertEqual(out[181],1);self.assertEqual(out[:116],expected[:116]);size=expected[144];self.assertEqual(out[116:116+size],expected[116:116+size]);self.assertEqual(out[144:181],expected[144:181])
        print('Native/server complete rounds:',24,'actions:',turns)
    def test_invalid_actions_are_atomic_and_bots_do_not_peek(self):
        b=Board();before=packed(b)
        for op,args in ((DRAW,[]),(PASS,[]),(PLAY,[99,0]),(PLAY,[b.opening,2])):
            with self.assertRaises(ValueError):b.apply(op,args)
            self.assertEqual(packed(b),before)
        choice=choose_bot(b,2);p=b.turn;other=next(q for q in range(4) if q!=p and b.hand[q]);b.hand[other]=list(reversed(b.hand[other]));b.bag.reverse();self.assertEqual(choose_bot(b,2),choice)
    def test_blocked_tie_and_domino_zero_opponent(self):
        b=Board();b.hand=[[1],[],[1],[]];b.finish();self.assertEqual((b.winner,b.award),(0,0))
        b.hand=[[0],[],[],[]];b.finish(2);self.assertEqual((b.winner,b.award),(4,0))
        b.hand=[[3],[],[1],[]];b.finish();self.assertEqual((b.winner,b.award),(4,2))
if __name__=='__main__':unittest.main()
