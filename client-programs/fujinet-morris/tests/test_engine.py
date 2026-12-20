import unittest,sys
from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from morris_engine import *
from test_rules import packet
class Clock:
    def __init__(self):self.now=1.
    def __call__(self):return self.now
class EngineTests(unittest.TestCase):
    def setUp(self):self.clock=Clock();self.e=MorrisEngine(self.clock);self.seq=0
    def send(self,key,op=STATE,args=(),rev=None,table=0,slot=0):
        self.clock.now+=.25;self.seq+=1;t=self.e.tables[table];q=packet(self.seq,op,table,t.revision if rev is None else rev,args,slot);return self.e.handle(key,q)[0]
    def test_shared_moves_capture_and_duplicate(self):
        self.assertEqual(self.send('a')[9],0);self.assertEqual(self.send('b')[9],1);t=self.e.tables[0]
        for key,z in [('a',0),('b',8),('a',1),('b',9)]:self.assertEqual(self.send(key,PLACE,[z])[3],0)
        self.assertEqual(self.send('a',PLACE,[2])[48],1);self.assertEqual(self.send('b',TAKE,[0])[3],1)
        self.clock.now+=.25;q=packet(99,TAKE,rev=t.revision,args=[8]);r=self.e.handle('a',q);rev=t.revision;self.assertEqual(r[0][3],0);self.assertEqual(self.e.handle('a',q),r);self.assertEqual(t.revision,rev)
        self.assertEqual(self.send('b',PLACE,[10],rev=rev-1)[3],1)
    def test_host_bot_slots_rematch_leave_expiry(self):
        self.send('a');self.assertEqual(self.send('a',CONFIG,[2,2,0])[3],0);self.assertEqual(self.send('b')[3],1);self.send('a',FILL_START);t=self.e.tables[0];self.assertEqual(t.botmask,2)
        self.send('a',PLACE,[0]);self.clock.now+=1;self.e.advance();self.assertEqual(t.board.turn,0)
        t.phase=t.board.phase=WON;t.board.winner=0;t.due=None;self.send('a',READY);self.assertEqual((t.phase,t.starter,t.board.turn),(PLAYING,1,1))
        self.send('a',LEAVE);self.assertEqual(self.e.tables[0].phase,WAIT)
        self.send('a');self.send('b');self.clock.now+=181;self.send('c');self.assertEqual(self.e.tables[0].players[0],('c',0))
    def test_strict_packets_and_two_human_votes(self):
        self.send('a');self.send('b');t=self.e.tables[0]
        self.assertEqual(self.send('b',CONFIG,[0,0,0])[3],1);self.assertEqual(self.send('a',PLACE,[24])[3],1)
        self.assertEqual(self.send('a',PLACE,[0,1])[3],1);self.assertEqual(self.e.handle('a',packet(199,table=9))[0][3],1)
        t.phase=t.board.phase=WON;t.board.winner=2;self.send('a',READY);self.assertEqual(t.phase,WON);self.send('b',READY);self.assertEqual((t.phase,t.board.turn),(PLAYING,1))
        self.send('a',LEAVE);self.assertEqual(t.phase,LEFT);self.send('b',LEAVE);self.assertEqual(self.e.tables[0].phase,WAIT)
if __name__=='__main__':unittest.main()
