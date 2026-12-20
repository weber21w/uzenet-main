import unittest,sys,random,subprocess,struct,copy
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from morris_rules import *
def pack(g):return bytes(g.board+g.reserve+[g.turn,g.phase,g.winner,g.capture,g.quiet])+struct.pack('<H',g.moves)+bytes([g.frm,g.to,g.taken])
def packet(seq=1,op=1,table=0,rev=0,args=(),slot=0):return bytes([20,seq&255,slot,op,table,rev&255,rev>>8,len(args),*args,*([0]*(3-len(args))),0])
class RulesTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        exe=ROOT/'default/rules-check.exe';subprocess.run(['C:/mingw32/bin/gcc.exe','-O2','-Wall',str(ROOT/'tests/rules_check.c'),'-o',str(exe)],check=True);cls.exe=exe
    def native(self):
        p=subprocess.Popen([str(self.exe)],stdin=subprocess.PIPE,stdout=subprocess.PIPE);self.addCleanup(lambda:(p.stdin.close(),p.stdout.close(),p.wait()))
        def call(cmd,g,op=0,a=0,b=0,level=1,seed=197):
            p.stdin.write(bytes([cmd])+pack(g)+bytes([op,a,b,level,seed&255,seed>>8]));p.stdin.flush();r=p.stdout.read(42);self.assertEqual(len(r),42);return r
        return call
    def fixture(self,white,blue,turn=0):
        g=Board();g.reserve=[0,0];g.turn=turn
        for z in white:g.board[z]=1
        for z in blue:g.board[z]=2
        return g
    def test_graph_independent_coordinates(self):
        xy=[(a,b) for k in (0,1,2) for a,b in ((k,k),(3,k),(6-k,k),(6-k,3),(6-k,6-k),(3,6-k),(k,6-k),(k,3))]
        edges=set()
        for a,(x,y) in enumerate(xy):
            for b,(u,v) in enumerate(xy):
                if a==b or not (x==u or y==v):continue
                # The center gap forbids N-S/E-W links across the inner square.
                if (x==u==3 and min(y,v)<3<max(y,v)) or (y==v==3 and min(x,u)<3<max(x,u)):continue
                if not any(c not in (a,b) and ((x==u==w and min(y,v)<q<max(y,v)) or (y==v==q and min(x,u)<w<max(x,u))) for c,(w,q) in enumerate(xy)):edges.add((a,b))
        self.assertEqual(sum(adjacent(a,b) for a in range(24) for b in range(24)),64)
        self.assertEqual({(a,b) for a in range(24) for b in range(24) if adjacent(a,b)},edges)
        self.assertEqual(len(MILLS),16)
        for m in MILLS:
            self.assertTrue(adjacent(m[0],m[1]) and adjacent(m[1],m[2]));self.assertTrue(len({xy[z][0] for z in m})==1 or len({xy[z][1] for z in m})==1)
    def test_placement_capture_and_protection(self):
        g=Board()
        for z in (0,8,1,9):g.action(PLACE,z)
        g.action(PLACE,2);self.assertEqual((g.turn,g.capture),(0,1));self.assertFalse(g.legal(PLACE,3));g.action(TAKE,8);self.assertEqual(g.turn,1)
        g=self.fixture([0,1,2,3],[8,9,10,12]);g.capture=1
        self.assertFalse(g.legal(TAKE,8));self.assertTrue(g.legal(TAKE,12));g.board[12]=0;self.assertTrue(g.legal(TAKE,8))
    def test_double_mill_one_capture_and_reforming(self):
        g=Board();g.board[0]=g.board[2]=g.board[9]=g.board[17]=1;g.board[8]=g.board[10]=2;g.reserve=[5,7]
        g.action(PLACE,1);self.assertEqual(g.capture,1);g.action(TAKE,8);self.assertEqual((g.turn,g.capture),(1,0));self.assertFalse(g.legal(TAKE,10))
        g=self.fixture([0,1,2,16],[8,9,12,14]);g.action(MOVE,1,7) if g.legal(MOVE,1,7) else None
        g.board[1]=0;g.board[9]=1;g.turn=0;g.action(MOVE,9,1);self.assertTrue(g.capture)
    def test_flying_and_loss(self):
        g=self.fixture([0,1,3],[8,9,11,13]);self.assertTrue(g.legal(MOVE,0,20));self.assertFalse(g.legal(MOVE,8,20));g.board[5]=1;self.assertFalse(g.legal(MOVE,0,20));self.assertTrue(g.legal(MOVE,0,7))
        g=self.fixture([0,1,2],[8,9,11]);g.capture=1;g.action(TAKE,11);self.assertEqual((g.phase,g.winner),(WON,0))
        # Captures during placement do not cause premature defeat.
        g=Board();g.board[:3]=[1]*3;g.board[8]=2;g.capture=1;g.action(TAKE,8);self.assertEqual(g.phase,PLAY)
    def test_blocked_and_quiet_draw(self):
        g=self.fixture([1,3,5,7,9,11,13,15],[0,2,4,6],1);self.assertFalse(g.has_move(1));g.turn=0;g.end();self.assertEqual((g.phase,g.winner),(WON,0))
        g=self.fixture([0,3,5,16],[8,11,13,20]);g.quiet=99;g.action(MOVE,0,1);self.assertEqual((g.phase,g.winner),(WON,2))
    def test_exact_repetition_c_and_python(self):
        g=self.fixture([0,3,5,16],[8,11,13,20]);call=self.native();call(0,Board());call(4,g);g.record()
        for a,b in [(0,1),(8,9),(1,0),(9,8)]*2:
            r=call(2,g,MOVE,a,b);g.action(MOVE,a,b);self.assertEqual(r[:36],pack(g))
        self.assertEqual((g.phase,g.winner),(WON,2))
    def test_random_legal_c_parity(self):
        call=self.native();rng=random.Random(773)
        for _ in range(2500):
            g=Board();g.board=[rng.randrange(3) for _ in range(24)];g.reserve=[0,0] if rng.randrange(2) else [rng.randrange(10),rng.randrange(10)];g.turn=rng.randrange(2);g.capture=rng.randrange(2);op=rng.choice([PLACE,MOVE,TAKE]);a=rng.randrange(26);b=rng.randrange(26);r=call(1,g,op,a,b);self.assertEqual(bool(r[36]),g.legal(op,a,b))
    def test_full_matches_bot_and_state_parity(self):
        call=self.native();lengths=[]
        for match in range(6):
            g=Board();r=call(0,g);g.record();self.assertEqual(r[:36],pack(g));seed=197+match
            for n in range(600):
                if g.phase==WON:break
                level=(match+g.turn)%3;args,newseed=choose_bot(g,level,seed);r=call(3,g,level=level,seed=seed);self.assertEqual(tuple(r[37:40]),args);self.assertEqual(int.from_bytes(r[40:42],'little'),newseed);seed=newseed
                op,a,b=args;r=call(2,g,op,a,b);g.action(op,a,b);self.assertEqual(r[:36],pack(g));self.assertEqual(r[36],1)
                self.assertLessEqual(g.count(0)+g.reserve[0],9);self.assertLessEqual(g.count(1)+g.reserve[1],9)
            self.assertEqual(g.phase,WON);lengths.append(n)
        print('Six complete C/Python bot matches:',lengths)
if __name__=='__main__':unittest.main()
