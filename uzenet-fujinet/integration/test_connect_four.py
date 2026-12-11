import random,unittest
from connect_four_adapter import Table,ConnectFourAdapter

class ConnectFourTests(unittest.TestCase):
    def test_wins_and_full_column(self):
        for dx,dy,x,y in ((1,0,2,6),(0,1,0,3),(1,1,2,3),(1,-1,2,6)):
            t=Table();t.start()
            for i in range(1,4):t.board[(y+i*dy)*8+x+i*dx]=1
            for row in range(y+1,7):
                if not t.board[row*8+x]:t.board[row*8+x]=2
            t.drop(1,x,t.revision);self.assertEqual(t.result,1)
        t=Table();t.start()
        for y in range(7):t.board[y*8]=1+y%2
        old=t.board[:]
        with self.assertRaises(ValueError):t.drop(1,0,t.revision)
        self.assertEqual(t.board,old)

    def test_draw(self):
        t=Table();t.start();t.board=[int(c) for y in range(7) for c in ('11221122' if y%2==0 else '22112211')]
        t.board[0]=0;t.drop(1,0,t.revision);self.assertEqual((t.phase,t.result),(2,3))

    def test_random_games_against_independent_scan(self):
        rng=random.Random(65)
        for _ in range(200):
            t=Table();t.start()
            while t.phase==1:
                column=rng.choice([x for x in range(8) if not t.board[x]])
                t.drop(t.turn,column,t.revision)
                winner=0
                for y in range(7):
                    for x in range(8):
                        for dx,dy in ((1,0),(0,1),(1,1),(1,-1)):
                            line=[t.board[(y+i*dy)*8+x+i*dx] for i in range(4) if 0<=x+i*dx<8 and 0<=y+i*dy<7]
                            if len(line)==4 and line[0] and len(set(line))==1:winner=line[0]
                self.assertEqual(t.result,winner or (3 if all(t.board) else 0))

    def test_tables_duplicates_rematch_disconnect(self):
        now=[0];a=ConnectFourAdapter(clock=lambda:now[0]);seq={}
        def call(uid,op,arg=0,rev=None,table=0):
            now[0]+=.3;seq[uid]=seq.get(uid,0)+1
            r=bytes([6,seq[uid]%256,0,op,table,arg,a.tables[table].revision if rev is None else rev])
            return r,a.handle(uid,r)[0]
        self.assertEqual(call(10,1)[1][8:10],bytes([0,1]))
        self.assertEqual(call(20,1)[1][8:10],bytes([1,2]))
        self.assertEqual(call(30,1)[1][3],1)
        self.assertEqual(call(20,2,1)[1][3],1)
        self.assertEqual(call(10,2,0,rev=0)[1][3],1)
        for uid,col in ((10,0),(20,1),(10,0),(20,1),(10,0),(20,1),(10,0)):
            r,f=call(uid,2,col);self.assertEqual(f[3],0)
            self.assertEqual(a.handle(uid,r),[f])
        self.assertEqual(a.tables[0].result,1)
        self.assertEqual(call(10,2,0)[1][3],1)
        call(10,3);self.assertEqual(a.tables[0].phase,2)
        call(20,3);self.assertEqual(a.tables[0].phase,1)
        self.assertFalse(any(a.tables[0].board))
        self.assertEqual(call(10,1,table=1)[1][3],1)
        call(20,5);self.assertEqual(call(10,1)[1][11],4)
        self.assertEqual(call(20,1)[1][3],1)
        call(10,5);call(20,1);call(10,1)
        now[0]+=59;call(10,1);now[0]+=2;call(10,1)
        self.assertEqual(a.tables[0].result,4)
        call(10,5);self.assertEqual(a.tables[0].players,[None,None])
        self.assertEqual(a.handle(1,b'bad'),[])
        self.assertEqual(a.handle(1,bytes([6,1,0,1,16,0,0]))[0][3],1)

if __name__=='__main__':unittest.main()
