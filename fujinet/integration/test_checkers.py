import random
import unittest
from checkers_adapter import Table, CheckersAdapter

class CheckersTests(unittest.TestCase):
    def board(self, pieces, turn=1):
        t=Table();t.start();t.board=[0]*64;t.turn=turn
        for square,piece in pieces.items():t.board[square]=piece
        return t

    def test_opening(self):
        t=Table();t.start()
        self.assertEqual(t.board.count(1),12);self.assertEqual(t.board.count(2),12)
        self.assertEqual(len(t.moves(1)),7)
        before=t.board[:]
        for player,src,dst,rev in [(2,40,33,1),(1,17,26,0),(1,0,9,1),(1,17,16,1)]:
            with self.assertRaises(ValueError):t.drop(player,src,dst,rev)
        self.assertEqual(t.board,before)
        t.drop(1,17,26,1);self.assertEqual(t.turn,2)

    def test_mandatory_multi_jump(self):
        t=self.board({17:1,21:1,26:2,44:2,62:2})
        self.assertEqual(t.moves(1),[(17,35)])
        with self.assertRaises(ValueError):t.drop(1,21,28,t.revision)
        t.drop(1,17,35,t.revision)
        self.assertEqual((t.turn,t.forced),(1,35));self.assertEqual(t.board[26],0)
        self.assertEqual(t.moves(1),[(35,53)])
        t.drop(1,35,53,t.revision);self.assertEqual((t.turn,t.forced),(2,255))

    def test_crowning_ends_turn_and_kings_reverse(self):
        t=self.board({42:1,51:2,53:2,7:2})
        t.drop(1,42,60,t.revision)
        self.assertEqual((t.board[60],t.turn,t.forced),(3,2,255))
        t=self.board({35:3,26:2,62:2})
        self.assertIn((35,17),t.moves(1))
        t=self.board({35:1,26:2,62:2})
        self.assertNotIn((35,17),t.moves(1))

    def test_blocked_win_and_repetition(self):
        t=self.board({17:1,26:2});t.drop(1,17,35,t.revision)
        self.assertEqual((t.phase,t.result),(2,1))
        t=self.board({1:3,62:4});t.history={(tuple(t.board),1):1}
        for _ in range(2):
            for p,s,d in [(1,1,8),(2,62,55),(1,8,1),(2,55,62)]:t.drop(p,s,d,t.revision)
        self.assertEqual((t.phase,t.result),(2,3))

    def test_complete_games(self):
        rng=random.Random(8)
        for _ in range(30):
            t=Table();t.start()
            for n in range(1000):
                if t.phase==2:break
                moves=t.moves(t.turn);self.assertTrue(moves)
                src,dst=rng.choice(moves);t.drop(t.turn,src,dst,t.revision)
                self.assertLessEqual(sum(bool(p) for p in t.board),24)
                self.assertTrue(all(not p or (i//8+i%8)%2 for i,p in enumerate(t.board)))
            self.assertEqual(t.phase,2)

    def test_quiet_draw_and_both_players_rematch(self):
        t=self.board({1:3,62:4});t.quiet=79
        t.drop(1,1,8,t.revision);self.assertEqual((t.phase,t.result),(2,3))
        now=[0];a=CheckersAdapter(lambda:now[0])
        def call(uid,seq,op):
            now[0]+=.3
            return a.handle(uid,bytes([8,seq,0,op,0,0,0,a.tables[0].revision]))[0]
        call(1,1,1);call(2,1,1)
        t=a.tables[0];t.phase,t.result=2,1
        self.assertEqual(call(1,2,3)[3],0);self.assertEqual(t.phase,2)
        self.assertEqual(call(2,2,3)[3],0)
        self.assertEqual((t.phase,t.ready,t.turn,t.board.count(1),t.board.count(2)),(1,0,1,12,12))

    def test_adapter_duplicate_stale_leave_and_expiry(self):
        now=[0];a=CheckersAdapter(lambda:now[0]);seq=[0]
        def call(uid,op=1,src=0,dst=0,rev=None,table=0):
            now[0]+=.3;seq[0]=(seq[0]+1)%256
            request=bytes([8,seq[0],0,op,table,src,dst,a.tables[table].revision if rev is None else rev])
            return request,a.handle(uid,request)[0]
        self.assertEqual(call(1)[1][3],0);self.assertEqual(call(2)[1][3],0)
        request,response=call(1,2,17,26)
        self.assertEqual(response[3],0);self.assertEqual(a.handle(1,request),[response])
        self.assertEqual(call(2,2,40,33,rev=0)[1][3],1)
        self.assertEqual(call(3)[1][3],1)
        self.assertEqual(call(1,table=1)[1][3],1)
        call(1,5);self.assertEqual(a.tables[0].result,4)
        call(2,5);self.assertIsInstance(a.tables[0],Table)
        call(1);now[0]+=61;call(2);self.assertEqual(a.tables[0].players,[(2,0),None])

if __name__=='__main__':unittest.main()
