import sys,unittest,random,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from blokus_rules import *
def packed(b):return b.packed_board()+b''.join(u.to_bytes(3,'little') for u in b.used)+bytes([*b.last,b.passed,b.turn])
def packet(seq,op=1,table=0,rev=0,args=(),slot=0):return bytes([15,seq&255,slot,op,table,rev&255,rev>>8,len(args),*args,*([0]*(3-len(args))),0])
def native(records):
    exe=ROOT/'default/rules_check.exe'
    if not exe.exists() or exe.stat().st_mtime<max((ROOT/'rules.h').stat().st_mtime,(ROOT/'tests/rules_check.c').stat().st_mtime):
        subprocess.run(['C:/mingw32/bin/gcc.exe','-O2','-std=c99',str(ROOT/'tests/rules_check.c'),'-o',str(exe)],check=True)
    out=subprocess.run([str(exe)],input=b''.join(records),stdout=subprocess.PIPE,check=True).stdout
    assert len(out)==len(records)*228
    return [out[i:i+228] for i in range(0,len(out),228)]
def record(b,op,args):return bytes([op])+packed(b)+bytes(args)+bytes(5-len(args))
def oracle(b,p,k,o,r,c):
    if p not in range(4) or k not in range(21) or o not in range(8) or b.used[p]&(1<<k) or b.passed&(1<<p):return False
    cells={(r+y,c+x) for x,y in FORMS[k][o]}
    if any(not(0<=y<20 and 0<=x<20) or b.grid[y*20+x] for y,x in cells):return False
    own={(z//20,z%20) for z,v in enumerate(b.grid) if v==p+1}
    if any((y+dy,x+dx) in own for y,x in cells for dy,dx in ((0,1),(0,-1),(1,0),(-1,0))):return False
    if not own:return (19 if p>=2 else 0,19 if p in (1,2) else 0) in cells
    return any((y+dy,x+dx) in own for y,x in cells for dy,dx in ((1,1),(1,-1),(-1,1),(-1,-1)))
class RulesTests(unittest.TestCase):
    def test_all_free_shapes(self):
        self.assertEqual([SIZES.count(n) for n in range(1,6)],[1,1,2,5,12]);self.assertEqual(sum(SIZES),89)
        canonical=set()
        for fs in FORMS:
            canonical.add(min(tuple(map(tuple,s)) for s in fs))
            for s in fs:
                self.assertEqual(len(set(map(tuple,s))),len(s));self.assertEqual(min(x for x,y in s),0);self.assertEqual(min(y for x,y in s),0)
                seen={tuple(s[0])}
                while True:
                    more=seen|{(x,y) for x,y in s if any(abs(x-a)+abs(y-b)==1 for a,b in seen)}
                    if more==seen:break
                    seen=more
                self.assertEqual(len(seen),len(s))
        self.assertEqual(len(canonical),21)
    def test_corner_edge_opponent_and_score(self):
        b=Board();self.assertTrue(b.legal(0,0,0,0,0));self.assertFalse(b.legal(0,0,0,1,1));b.apply(PLACE,[0,0,0])
        self.assertFalse(b.legal(0,1,0,0,1));self.assertTrue(b.legal(0,1,0,1,1));b.grid[20]=2
        self.assertTrue(b.legal(0,1,0,1,1));self.assertEqual(b.score(0),-88)
        b.used[0]=(1<<21)-1;b.last[0]=0;self.assertEqual(b.score(0),20);b.last[0]=1;self.assertEqual(b.score(0),15)
        with self.assertRaises(ValueError):Board().apply(PASS,[])
    def test_native_rules_against_independent_oracle(self):
        rng=random.Random(2026);b=Board();records=[];expected=[]
        for turn in range(72):
            for _ in range(35):
                p=rng.randrange(4);k=rng.randrange(21);o=rng.randrange(8);r=rng.randrange(-2,22);c=rng.randrange(-2,22)
                want=oracle(b,p,k,o,r,c);self.assertEqual(b.legal(p,k,o,r,c),want)
                records.append(record(b,0,[p,k,o,r&255,c&255]));expected.append(want)
            candidates=list(b.candidates())
            if candidates:
                k,o,r,c=rng.choice(candidates);z=r*20+c;b.apply(PLACE,[k*8+o,z&255,z>>8])
            else:b.apply(PASS,[])
            if b.passed==15:break
        for out,want in zip(native(records),expected):self.assertEqual(bool(out[218]),want)
    def test_native_server_bots_and_complete_match(self):
        b=Board();seed=197;count=0;records=[];expected=[]
        while b.passed!=15:
            level=count%3;records.append(record(b,1,[level,seed&255,seed>>8]));(op,args),seed=choose_bot(b,level,seed)
            expected.append((op,args,seed));b.apply(op,args);count+=1;self.assertLess(count,89)
        for out,(op,args,seed) in zip(native(records),expected):
            self.assertEqual(out[218],op==PLACE);self.assertEqual(list(out[219:222]),args if args else [0,0,0]);self.assertEqual(int.from_bytes(out[222:224],'little'),seed)
        self.assertEqual(sum(b.grid.count(p+1) for p in range(4)),sum(sum(SIZES[k] for k in range(21) if b.used[p]&(1<<k)) for p in range(4)))
        self.assertEqual(b.winner,sum(1<<p for p in range(4) if b.score(p)==max(b.score(q) for q in range(4))))
        print('Full mixed-level match:',count,'turns; scores',[b.score(p) for p in range(4)])
if __name__=='__main__':unittest.main()
