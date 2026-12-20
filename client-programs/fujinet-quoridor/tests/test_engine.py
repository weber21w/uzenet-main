import unittest,sys,random,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from quoridor_engine import *
from quoridor_rules import *
from test_rules import packet
class First:
    def choice(self,items):return items[0]
class Engine(unittest.TestCase):
    def test_bot_ticks_are_bounded_and_fair(self):
        clock=[0.];e=QuoridorEngine(lambda:clock[0],First())
        for i in (0,1):
            t=e.tables[i];t.players[0]=('host'+str(i),0);t.configure(0,4,0,0);t.fill_start(0);t.action(0,MOVE,[67])
        clock[0]=1;e.advance();self.assertEqual(e.tables[0].board.turn,0);self.assertEqual(e.tables[1].board.turn,2)
        e.advance();self.assertEqual(e.tables[1].board.turn,0)
    def test_atomic_moves_retry_and_stale_fences(self):
        clock=[0.];e=QuoridorEngine(lambda:clock[0],First());seq={}
        def call(uid,op=STATE,args=(),rev=None):
            clock[0]+=.3;seq[uid]=seq.get(uid,0)+1;t=e.tables[0]
            return e.handle(uid,packet(seq[uid],op,rev=t.revision if rev is None else rev,args=args))[0]
        self.assertEqual(call('a')[8],WAIT);self.assertEqual(call('b')[8],PLAYING);t=e.tables[0]
        rev=t.revision;old=t.board.pack();self.assertEqual(call('a',WALL,[0,8,0])[3],1);self.assertEqual(t.board.pack(),old)
        clock[0]+=.3;wire=packet(3,WALL,rev=rev,args=[0,3,3]);reply=e.handle('a',wire);self.assertEqual(reply[0][3],0);after=t.board.pack()
        self.assertEqual(e.handle('a',wire),reply);self.assertEqual(t.board.pack(),after)
        self.assertEqual(call('a',MOVE,[67],rev)[3],1);self.assertEqual(t.board.pack(),after)
        self.assertEqual(call('b',WALL,[1,3,3])[3],1);self.assertEqual(t.board.pack(),after)
    def test_host_reserved_bots_and_timing(self):
        clock=[0.];e=QuoridorEngine(lambda:clock[0],First());seq={}
        def call(uid,op=STATE,args=()):
            clock[0]+=.3;seq[uid]=seq.get(uid,0)+1;t=e.tables[4]
            return e.handle(uid,packet(seq[uid],op,4,t.revision,args))[0]
        call('host');self.assertEqual(call('host',CONFIG,[2,2,2])[3],0);friend=call('friend');self.assertEqual(friend[9],2)
        t=e.tables[4];before=(t.botmask,t.difficulty,t.speed,t.revision)
        self.assertEqual(call('friend',CONFIG,[0,0,0])[3],1);self.assertEqual((t.botmask,t.difficulty,t.speed,t.revision),before)
        self.assertEqual(call('host',CONFIG,[4,0,0])[3],1);self.assertEqual(call('host',FILL_START)[3],0);self.assertEqual(t.botmask,10)
        t.action(0,MOVE,[67]);due=t.due;old=t.board.pack();clock[0]=due-.01;e.advance();self.assertEqual(t.board.pack(),old)
        clock[0]=due;e.advance();self.assertEqual(t.board.turn,2);self.assertEqual(t.moves,2);self.assertNotEqual(t.board.pack(),old)
        e.remove(('host',0));self.assertEqual(t.phase,LEFT);self.assertIsNone(t.due);e.remove(('friend',0));self.assertEqual(e.tables[4].phase,WAIT)
    def test_win_and_human_only_rematch(self):
        clock=[0.];e=QuoridorEngine(lambda:clock[0],First());t=e.tables[0];t.players[0]=('h',0);t.configure(0,4,1,0);t.fill_start(0)
        t.board.pawn=[13,255,0,255];t.action(0,MOVE,[4]);self.assertEqual(t.phase,WON)
        clock[0]=1;reply=e.handle('h',packet(1,READY,rev=t.revision))[0];self.assertEqual(reply[3],0);self.assertEqual(t.phase,PLAYING);self.assertEqual(t.botmask,4);self.assertEqual(t.board.stock,[10,0,10,0])
    def test_complete_bot_matches_and_c_parity(self):
        cases=[];rng=random.Random(71)
        for n in (2,4):
            b=Board(n);seed=197;previous=[NONE]*4
            for turn in range(400):
                p=b.turn
                if turn<18:
                    for level in range(3):
                        trialseed=rng.randrange(65536);(op,args),newseed=choose_bot(b,level,trialseed,previous[p]);cases.append((level,trialseed,previous[p],b.pack(),[newseed,op,*(args+[0,0,0])[:3]]))
                (op,args),seed=choose_bot(b,2,seed,previous[p]);old=b.pawn[p];b.apply(op,args)
                if op==MOVE:previous[p]=old
                self.assertEqual(sum(b.stock)+sum(r.bit_count() for r in b.h+b.v),20)
                self.assertNotIn(NONE,[b.distance(b.pawn[q],q) for q in range(4) if b.mask&(1<<q)])
                if b.winner!=NONE:break
            else:self.fail(str(n)+'-player Hard bot game did not finish')
            print(n,'player Hard game finished in',turn+1,'turns')
        wire=''.join(' '.join(map(str,[level,seed,last,*packed]))+'\n' for level,seed,last,packed,expected in cases)
        result=subprocess.run([str(ROOT/'default/bots-check.exe')],input=wire,text=True,capture_output=True,check=True)
        self.assertEqual([list(map(int,line.split())) for line in result.stdout.splitlines()],[case[-1] for case in cases]);print('Compared',len(cases),'native/server bot decisions')
if __name__=='__main__':unittest.main()
