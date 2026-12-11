import sys
from pathlib import Path
import unittest
import random
import subprocess
from collections import Counter
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from checkers_engine import *
def packet(seq,op=STATE,table=0,rev=0,path=(),slot=0):return bytes([13,seq%256,slot,op,table,rev&255,rev>>8,len(path),*path])+bytes(122-len(path))
class Rules(unittest.TestCase):
    def test_geometry_and_setups(self):
        self.assertEqual(len(set(COORDS)),121)
        self.assertEqual(Counter(camp(i) for i in range(121)),{0:61,1:10,2:10,3:10,4:10,5:10,6:10})
        for n in (2,3,4,6):
            b=initial(n);self.assertEqual(sum(bool(p) for p in b),n*10)
            for p in range(1,7):self.assertEqual(b.count(p),10 if mask_for(n)&1<<(p-1) else 0)
    def test_chain_goal_and_no_capture(self):
        b=[0]*121;idx=INDEX
        path=[idx[0,r] for r in (3,1,-1,-3)]
        b[path[0]]=1
        for r in (2,0,-2):b[idx[0,r]]=4
        self.assertTrue(path_legal(b,1,path));self.assertFalse(path_legal(b,1,path+[path[1]]))
        self.assertFalse(path_legal(b,1,path+[idx[1,-3]]))
        b[idx[0,0]]=0;self.assertFalse(path_legal(b,1,path))
        # A marble inside its target may never land outside it.
        b=[0]*121;a=next(i for i in range(121) if camp(i)==4 and any(neighbor(i,d) is not None and camp(neighbor(i,d))!=4 for d in range(6)))
        z=next(neighbor(a,d) for d in range(6) if neighbor(a,d) is not None and camp(neighbor(a,d))!=4);b[a]=1
        self.assertFalse(path_legal(b,1,[a,z]))
    def test_random_play_conserves_and_c_parity(self):
        rng=random.Random(724);samples=[]
        for n in (2,3,4,6):
            b=initial(n);colors=[p for p in range(1,7) if b.count(p)]
            for turn in range(180):
                p=colors[turn%n];paths=list(legal_paths(b,p))
                for path in rng.sample(paths,min(len(paths),3)):
                    samples.append((p,b[:],path,True))
                for _ in range(3):
                    path=[rng.randrange(121) for _ in range(rng.randrange(2,7))];samples.append((p,b[:],path,path_legal(b,p,path)))
                if paths:
                    path=rng.choice(paths);before=Counter(b);b[path[0]]=0;b[path[-1]]=p;self.assertEqual(Counter(b),before)
        exe=ROOT/'default/rules-check.exe'
        if not exe.exists():self.fail('Compile tests/rules_check.c before this suite')
        wire=''.join(' '.join(map(str,[p,len(path),*b,*path]))+'\n' for p,b,path,ok in samples)
        result=subprocess.run([str(exe)],input=wire,text=True,capture_output=True,check=True)
        self.assertEqual(list(map(int,result.stdout.split())),[int(ok) for p,b,path,ok in samples])
        print('Compared',len(samples),'C/Python paths across 720 random turns')
    def test_protocol_atomicity_retry_and_win(self):
        clock=[0.];e=CheckersEngine(clock=lambda:clock[0])
        def call(uid,seq,op=STATE,rev=0,path=()):clock[0]+=.3;return e.handle(uid,packet(seq,op,rev=rev,path=path))[0]
        self.assertEqual(call('a',1)[8],WAIT);self.assertEqual(call('b',1)[8],PLAYING)
        t=e.tables[0];old=t.board[:];rev=t.revision;path=next(legal_paths(t.board,1));req=packet(2,MOVE,rev=rev,path=path)
        clock[0]+=.3;r=e.handle('a',req);self.assertEqual(r[0][3],0);once=t.board[:]
        self.assertEqual(e.handle('a',req),r);self.assertEqual(t.board,once)
        self.assertEqual(call('a',3,MOVE,rev,path)[3],1);self.assertEqual(t.board,once)
        self.assertEqual(call('a',4,MOVE,t.revision,path)[3],1);self.assertEqual(t.board,once)
        # Deliberately construct a legal last step into the goal.
        t.board=[0]*121;goal=[i for i in range(121) if camp(i)==4]
        z=next(i for i in goal if any(neighbor(i,d) is not None and camp(neighbor(i,d))!=4 for d in range(6)))
        a=next(neighbor(z,d) for d in range(6) if neighbor(z,d) is not None and camp(neighbor(z,d))!=4)
        for i in goal:
            if i!=z:t.board[i]=1
        t.board[a]=1;t.turn=1;t.phase=PLAYING;t.move(1,[a,z]);self.assertEqual((t.phase,t.winner),(WON,1))
        self.assertEqual(call('a',5,READY,t.revision)[3],0);self.assertEqual(call('b',2,READY,t.revision)[3],0)
        self.assertEqual(t.phase,PLAYING);self.assertEqual(t.board,initial(2))
    def test_departure_expiry_and_slots(self):
        clock=[0.];e=CheckersEngine(clock=lambda:clock[0]);e.handle('a',packet(1));e.handle('a',packet(1,slot=1))
        self.assertEqual(e.tables[0].phase,PLAYING);clock[0]=181;e.handle('b',packet(1))
        self.assertEqual(e.tables[0].phase,WAIT);self.assertEqual(e.tables[0].players,[('b',0),None])
if __name__=='__main__':unittest.main()
