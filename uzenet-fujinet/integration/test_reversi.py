import random,unittest
from reversi_adapter import Table,ReversiAdapter

def reference(board,player):
    moves={}
    for square,piece in enumerate(board):
        if piece:continue
        captures=set()
        for end,own in enumerate(board):
            if own!=player:continue
            dx,dy=end%8-square%8,end//8-square//8
            if not (dx==0 or dy==0 or abs(dx)==abs(dy)):continue
            distance=max(abs(dx),abs(dy))
            if distance<2:continue
            sx,sy=dx//distance,dy//distance
            between=[(square//8+i*sy)*8+square%8+i*sx for i in range(1,distance)]
            if all(board[i]==3-player for i in between):captures.update(between)
        if captures:moves[square]=captures
    return moves

class ReversiTests(unittest.TestCase):
    def test_opening_and_invalid(self):
        t=Table();t.start();self.assertEqual(t.legal(1),[19,26,37,44])
        for player,square,rev in ((2,20,1),(1,0,1),(1,27,1),(1,19,0),(1,64,1)):
            with self.assertRaises(ValueError):t.drop(player,square,rev)
        t.drop(1,19,1);self.assertEqual((t.board.count(1),t.board.count(2)),(4,1))

    def test_multidirection(self):
        t=Table();t.start();t.board=[0]*64
        for dx,dy in ((-1,-1),(0,-1),(1,-1),(-1,0),(1,0),(-1,1),(0,1),(1,1)):
            t.board[(3+dy)*8+3+dx]=2;t.board[(3+2*dy)*8+3+2*dx]=1
        self.assertEqual(len(t.flips(1,27)),8);t.drop(1,27,t.revision)
        self.assertEqual(t.board.count(1),17);self.assertEqual((t.phase,t.result),(2,1))

    def test_full_games_passes_and_results(self):
        rng=random.Random(17);passes=0;draws=0
        for _ in range(60):
            t=Table();t.start()
            while t.phase==1:
                player=t.turn;moves=reference(t.board,player)
                self.assertEqual(set(t.legal(player)),set(moves))
                square=rng.choice(list(moves));expected=t.board[:]
                for i in moves[square]|{square}:expected[i]=player
                t.drop(player,square,t.revision);self.assertEqual(t.board,expected)
                other_moves=reference(expected,3-player);own_moves=reference(expected,player)
                if other_moves:self.assertEqual((t.phase,t.turn,t.passed),(1,3-player,0))
                elif own_moves:
                    self.assertEqual((t.phase,t.turn,t.passed),(1,player,3-player));passes+=1
                else:
                    self.assertEqual(t.phase,2)
                    difference=expected.count(1)-expected.count(2)
                    self.assertEqual(t.result,1 if difference>0 else 2 if difference<0 else 3)
                    draws+=difference==0
        self.assertGreater(passes,0);self.assertGreater(draws,0)

    def test_adapter_match_rematch_expiry(self):
        now=[0];a=ReversiAdapter(clock=lambda:now[0]);seq={}
        def call(uid,op,arg=0,rev=None,table=0):
            now[0]+=.3;seq[uid]=seq.get(uid,0)+1
            r=bytes([7,seq[uid]%256,0,op,table,arg,a.tables[table].revision if rev is None else rev])
            return r,a.handle(uid,r)[0]
        call(10,1);call(20,1);self.assertEqual(call(30,1)[1][3],1)
        self.assertEqual(call(20,2,19)[1][3],1)
        self.assertEqual(call(10,2,19,rev=0)[1][3],1)
        while a.tables[0].phase==1:
            t=a.tables[0];uid=10 if t.turn==1 else 20
            _,f=call(uid,1);self.assertEqual(len(f),90)
            hints=f[80:88];self.assertEqual([i for i in range(64) if hints[i//8]&(1<<(i%8))],t.legal(t.turn))
            req,f=call(uid,2,t.legal(t.turn)[0]);self.assertEqual(f[3],0);self.assertEqual(a.handle(uid,req),[f])
            call(30-uid,1)
        call(10,3);call(20,3);self.assertEqual(a.tables[0].board.count(0),60)
        call(20,5);self.assertEqual(call(10,1)[1][11],4)
        call(10,5);call(20,1);call(10,1)
        now[0]+=59;call(10,1);now[0]+=2;call(10,1);self.assertEqual(a.tables[0].result,4)
        call(10,5);self.assertEqual(a.tables[0].players,[None,None])

if __name__=='__main__':unittest.main()
