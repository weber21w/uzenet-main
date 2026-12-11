import sys,subprocess,unittest,random
from pathlib import Path
from collections import Counter
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from checkers_engine import *
from checkers_bots import choose_move
from test_rules import packet
class Bots(unittest.TestCase):
    def test_three_levels_c_python_parity_and_legal_play(self):
        rng=random.Random(77);samples=[];b=initial(6);history={p:(255,255) for p in range(1,7)}
        for turn in range(72):
            p=turn%6+1
            for level in range(3):
                seed=rng.randrange(65536);last=history[p];path,newseed=choose_move(b,p,level,seed,last)
                self.assertTrue(path_legal(b,p,path));samples.append((p,level,seed,last,b[:],path,newseed))
            selected=samples[-1][-2];history[p]=(selected[0],selected[-1]);before=Counter(b);b[selected[0]]=0;b[selected[-1]]=p;self.assertEqual(Counter(b),before)
        wire=''.join(' '.join(map(str,[p,l,seed,*last,*board]))+'\n' for p,l,seed,last,board,path,newseed in samples)
        result=subprocess.run([str(ROOT/'default/bots-check.exe')],input=wire,text=True,capture_output=True,check=True)
        expected=[[newseed,len(path),*path] for p,l,seed,last,board,path,newseed in samples]
        self.assertEqual([list(map(int,line.split())) for line in result.stdout.splitlines()],expected)
        self.assertNotEqual(choose_move(initial(6),1,0,197)[0],choose_move(initial(6),1,2,197)[0])
        print('Compared',len(samples),'C/Python bot decisions at all three levels')
    def test_host_configuration_permissions_and_reservations(self):
        clock=[0.];e=CheckersEngine(clock=lambda:clock[0]);seq={}
        def call(uid,op=STATE,args=(),table=6):
            clock[0]+=.3;seq[uid]=seq.get(uid,0)+1;t=e.tables[table]
            return e.handle(uid,packet(seq[uid],op,table,t.revision,args))[0]
        self.assertEqual(call('host')[3],0)
        self.assertEqual(call('host',CONFIG,[2,2,2])[3],0) # reserve P2
        self.assertEqual(call('friend')[9],3) # gets P3, not reserved P2
        t=e.tables[6];before=(t.botmask,t.difficulty,t.speed,t.revision)
        self.assertEqual(call('friend',CONFIG,[0,0,0])[3],1);self.assertEqual((t.botmask,t.difficulty,t.speed,t.revision),before)
        self.assertEqual(call('host',CONFIG,[4,0,0])[3],1) # cannot replace friend
        self.assertEqual(call('host',CONFIG,[2,3,0])[3],1)
        self.assertEqual(call('friend',FILL_START)[3],1)
        self.assertEqual(call('host',FILL_START)[3],0);self.assertEqual(t.phase,PLAYING);self.assertEqual(t.botmask,58)
        self.assertEqual(call('late')[3],1)
        s=t.snapshot(0);self.assertEqual(list(s[135:139]),[58,2,2,1])
    def test_bot_timing_rematch_leave_and_service_tick(self):
        from checkers_service import GameService
        clock=[0.];e=CheckersEngine(clock=lambda:clock[0]);t=e.tables[0];t.players[0]=('h',0)
        t.configure(1,8,2,2);t.fill_start(1);path=next(legal_paths(t.board,1));t.move(1,path);old=t.board[:]
        clock[0]=1.99;e.advance();self.assertEqual(t.board,old)
        clock[0]=2.;GameService(e,clock=lambda:clock[0]).tick();self.assertNotEqual(t.board,old);self.assertEqual(t.turn,1)
        self.assertEqual(Counter(t.board),Counter(old));self.assertIsNone(t.due)
        t.phase=WON;t.winner=1;t.due=None;t.bump();clock[0]+=.3
        reply=e.handle('h',packet(1,READY,rev=t.revision))[0];self.assertEqual(reply[3],0);self.assertEqual(t.phase,PLAYING);self.assertEqual(t.botmask,8)
        e.remove(('h',0));self.assertEqual(e.tables[0].phase,WAIT);self.assertEqual(e.tables[0].botmask,0)
    def test_all_speeds_and_no_legal_move(self):
        for speed,delay in enumerate(BOT_DELAYS):
            clock=[10.];t=Table(2,lambda:clock[0]);t.players[0]=('h',0);t.configure(1,8,1,speed);t.fill_start(1)
            t.move(1,next(legal_paths(t.board,1)));self.assertAlmostEqual(t.due,10+delay)
        # All target holes filled by this color => no move can leave the camp;
        # forcing a bot turn on that board must terminate without looping.
        t.board=[4 if camp(i)==1 else 0 for i in range(121)];t.turn=4;t.due=clock[0];t.advance();self.assertEqual(t.turn,1)
    def test_every_level_takes_a_winning_move(self):
        goal=[i for i in range(121) if camp(i)==4]
        z=next(i for i in goal if any(neighbor(i,d) is not None and camp(neighbor(i,d))!=4 for d in range(6)))
        a=next(neighbor(z,d) for d in range(6) if neighbor(z,d) is not None and camp(neighbor(z,d))!=4)
        b=[1 if i in goal and i!=z else 4 if camp(i)==1 else 0 for i in range(121)];b[a]=1
        for level in range(3):
            path,_=choose_move(b,1,level,197);self.assertTrue(path_legal(b,1,path));after=b[:];after[path[0]]=0;after[path[-1]]=1;self.assertTrue(won(after,1))
    def test_complete_hard_bot_matches(self):
        for n in (2,6):
            b=initial(n);original=Counter(b);colors=[p for p in range(1,7) if mask_for(n)&(1<<(p-1))];seed=197;history={p:(255,255) for p in colors}
            for turn in range(400):
                p=colors[turn%n];path,seed=choose_move(b,p,2,seed,history[p])
                if path:
                    self.assertTrue(path_legal(b,p,path));b[path[0]]=0;b[path[-1]]=p;history[p]=(path[0],path[-1])
                self.assertEqual(Counter(b),original)
                if won(b,p):break
            else:self.fail(str(n)+'-player seeded Hard match did not finish')
if __name__=='__main__':unittest.main()
