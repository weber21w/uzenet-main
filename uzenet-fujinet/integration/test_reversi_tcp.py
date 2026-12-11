import socket,time,unittest
from reversi_tcp import Peer
from reversi_adapter import Table

class AtariProtocolTests(unittest.TestCase):
    def pair(self,role):
        left,right=socket.socketpair();left.setblocking(False);right.settimeout(1)
        p=Peer.__new__(Peer);p.socket=left;p.connected=True;p.created=p.seen=time.monotonic();p.name='UZTEST';p.player=1;p.stage=0;p.input=bytearray();p.output=bytearray();p.table=Table();p.closed=False
        self.addCleanup(left.close);self.addCleanup(right.close)
        right.sendall(bytes([role])+b'ATARI\x9b');p.pump(time.monotonic());self.assertEqual(right.recv(128),b'UZTEST\x9b')
        return p,right

    def test_roles_orientation_and_fragmentation(self):
        for role,player in ((0,2),(1,1)):
            p,s=self.pair(role);self.assertEqual(p.player,player)
            self.assertEqual(p.table.board[27:29],[1,2]);self.assertEqual(p.table.legal(1),[20,29,34,43])
        p,s=self.pair(0)
        for part in (b'42,',b'13,1\x9b42,13',b',0\x9b'):
            s.sendall(part);p.pump(time.monotonic())
        self.assertFalse(p.closed);self.assertEqual((p.table.board.count(1),p.table.board.count(2)),(4,1));self.assertEqual(p.table.turn,2)

    def test_automatic_pass_and_peer_pass(self):
        for player in (1,2):
            p,s=self.pair(1 if player==1 else 0)
            p.table.board=[1]*64;p.table.board[0]=p.table.board[63]=0;p.table.board[1]=p.table.board[62]=2
            if player==2:
                s.sendall(b'22,5,0\x9b');p.pump(time.monotonic());self.assertEqual(s.recv(128),b'22,5,2\x9b')
            else:
                p.table.turn=2;s.sendall(b'22,5,2\x9b');p.pump(time.monotonic())
            self.assertEqual((p.table.turn,p.table.passed),(1,2))

    def test_resign_bounds_and_disconnect(self):
        for record in (b'22,5,5\x9b',b'200,5,0\x9b',b'x'*65,b'2,3,nan\x9b'):
            p,s=self.pair(0);s.sendall(record);p.pump(time.monotonic());self.assertTrue(p.closed);self.assertEqual(p.table.result,4)
        p,s=self.pair(1);s.close();p.pump(time.monotonic());self.assertTrue(p.closed)

if __name__=='__main__':unittest.main()
