import sys,unittest,random,subprocess,copy
from pathlib import Path
from collections import deque
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from quoridor_rules import *
def packet(seq,op=1,table=0,rev=0,args=(),slot=0):return bytes([14,seq%256,slot,op,table,rev&255,rev>>8,len(args),*args])+bytes(4-len(args))
def independent_edges(b):
    blocked=set()
    for r in range(8):
        for c in range(8):
            if b.h[r]&(1<<c):
                for x in (c,c+1):blocked.add(frozenset((r*9+x,(r+1)*9+x)))
            if b.v[r]&(1<<c):
                for y in (r,r+1):blocked.add(frozenset((y*9+c,y*9+c+1)))
    edges={a:[] for a in range(81)}
    for a in range(81):
        for z in range(81):
            if abs(a//9-z//9)+abs(a%9-z%9)==1 and frozenset((a,z)) not in blocked:edges[a].append(z)
    return edges
def independent_moves(b,p,edges):
    out=set();a=b.pawn[p]
    for z in edges[a]:
        if z not in b.pawn:out.add(z);continue
        dr=z//9-a//9;dc=z%9-a%9;rr=z//9+dr;cc=z%9+dc;back=rr*9+cc if 0<=rr<9 and 0<=cc<9 else None
        if back in edges[z] and back not in b.pawn:out.add(back)
        else:
            for side in edges[z]:
                if side not in b.pawn and ((side//9-z//9)*dr+(side%9-z%9)*dc)==0:out.add(side)
    return out
class Rules(unittest.TestCase):
    def test_setup_and_movement(self):
        for n in (2,4):
            b=Board(n);self.assertEqual(sum(b.stock),20);self.assertEqual(b.moves(0),[67,77,75]);self.assertEqual(b.distance(76,0),8)
        b=Board();b.pawn[0]=40;b.pawn[2]=31
        self.assertIn(22,b.moves(0));self.assertNotIn(30,b.moves(0));self.assertNotIn(32,b.moves(0))
        b.h[2]=1<<4;self.assertNotIn(22,b.moves(0));self.assertTrue({30,32}<=set(b.moves(0)))
        b=Board();b.pawn[0]=13;b.pawn[2]=4;self.assertTrue({3,5}<=set(b.moves(0))) # edge permits sideways
    def test_four_player_no_chain_jump(self):
        b=Board(4);b.pawn=[40,31,22,44]
        self.assertNotIn(22,b.moves(0));self.assertNotIn(13,b.moves(0));self.assertTrue({30,32}<=set(b.moves(0)))
        b.h[3]=1<<4;self.assertNotIn(31,b.moves(0));self.assertNotIn(30,b.moves(0)) # cannot jump through wall
    def test_overlap_crossing_and_reachable_path(self):
        b=Board();b.h[3]=1<<3
        for o,r,c in ((0,3,3),(0,3,2),(0,3,4),(1,3,3)):self.assertIsNone(b.wall_distances(0,o,r,c))
        self.assertIsNotNone(b.wall_distances(0,1,3,4)) # T junction is legal
        b=Board();b.pawn[0]=72;b.v[7]=1
        old=b.pack();self.assertIsNone(b.wall_distances(0,0,7,0));self.assertEqual(b.pack(),old) # close corner -> forbidden
        b=Board(4);b.pawn[1]=0;b.v[0]=1
        self.assertIsNone(b.wall_distances(0,0,0,0)) # must protect OTHER player's route too
    def test_win_and_forced_pass(self):
        b=Board();b.pawn[0]=13;b.pawn[2]=0;b.apply(MOVE,[4]);self.assertEqual(b.winner,0)
        with self.assertRaises(ValueError):b.apply(WALL,[0,1,1])
        b=Board();old=b.pack()
        with self.assertRaises(ValueError):b.apply(PASS,[])
        self.assertEqual(b.pack(),old)
        b=Board(4);b.pawn=[76,58,67,44];b.stock[0]=0;b.v[7]=(1<<3)|(1<<4);b.h[0]=(1<<0)|(1<<3)|(1<<6)
        self.assertEqual(b.moves(0),[]);self.assertNotIn(NONE,b.distances());b.apply(PASS,[]);self.assertEqual(b.turn,1)
    def test_random_graph_oracle_and_c_parity(self):
        rng=random.Random(96);cases=[]
        for n in (2,4):
            b=Board(n)
            for turn in range(160):
                edges=independent_edges(b);p=b.turn
                for q in range(4):
                    if b.mask&(1<<q):self.assertEqual(set(b.moves(q)),independent_moves(b,q,edges))
                cases.append((0,p,0,0,b.pack(),[len(b.moves(p)),*b.moves(p),*b.distances()]))
                for _ in range(5):
                    o=rng.randrange(2);r=rng.randrange(8);c=rng.randrange(8);legal=b.wall_distances(p,o,r,c) is not None
                    cases.append((1,o,r,c,b.pack(),[int(legal)]))
                args=None
                if b.stock[p] and rng.random()<.35:
                    choices=[(o,r,c) for o in range(2) for r in range(8) for c in range(8) if b.wall_distances(p,o,r,c) is not None]
                    if choices:args=list(rng.choice(choices));op=WALL
                if args is None:
                    choices=b.moves(p)
                    if not choices:break
                    args=[rng.choice(choices)];op=MOVE
                packed=b.pack();b.apply(op,args);cases.append((op,*((args+[0,0])[:3]),packed,[1,*b.pack()]))
                if b.winner!=NONE:b=Board(n)
        wire=''.join(' '.join(map(str,[op,a,b,c,*packed]))+'\n' for op,a,b,c,packed,expected in cases)
        result=subprocess.run([str(ROOT/'default/rules-check.exe')],input=wire,text=True,capture_output=True,check=True)
        self.assertEqual([list(map(int,line.split())) for line in result.stdout.splitlines()],[case[-1] for case in cases])
        print('Compared',len(cases),'C/Python actions and graph-oracle pawn moves')
if __name__=='__main__':unittest.main()
