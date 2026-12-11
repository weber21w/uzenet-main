import copy
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from backgammon_engine import *

class OnlineTests(unittest.TestCase):
    def setUp(self):
        self.now=1.; self.seq=0
        self.rng=random.Random(19)
        self.server=BackgammonAdapter(clock=lambda:self.now,die=lambda:self.rng.randrange(1,7))

    def call(self,uid,op=STATE,table=0,moves=(),seat=0,revision=None,ok=True):
        self.now+=.3; self.seq=(self.seq+1)%256
        if revision is None: revision=self.server.tables[table].revision
        request=bytes([9,self.seq,seat,op,table,revision&255,revision>>8,len(moves)])+bytes(sum((list(m) for m in moves),[]))+bytes(12-len(moves)*3)
        reply=self.server.handle(uid,request)[0]
        self.assertEqual(reply[:3],bytes([9,self.seq,seat])); self.assertEqual(reply[3],0 if ok else 1)
        self.assertEqual(struct.unpack('<HH',reply[4:8]),(0,len(reply)-8))
        return reply[8:],request,reply

    def test_join_turn_duplicate_and_stale(self):
        first,_,_=self.call(10); self.assertEqual(first[0],WAIT)
        self.call(20); t=self.server.tables[0]; self.assertEqual(t.phase,MOVE)
        uid=(10,20)[t.turn]; before=copy.deepcopy(t)
        # Atomic rejection: a legal partial turn followed by a bad move changes nothing.
        m=t.legal()[0][:3]
        self.call(uid,TURN,moves=[m,(25,24,0)],ok=False)
        self.assertEqual(t.board,before.board); self.assertEqual(t.remaining,before.remaining)
        trial=copy.deepcopy(t); moves=[]
        while trial.legal():
            m=trial.legal()[0]; moves.append(m[:3]); trial.apply(m)
        _,request,reply=self.call(uid,TURN,moves=moves)
        board=copy.deepcopy(t.board); revision=t.revision
        self.now+=.3
        self.assertEqual(self.server.handle(uid,request),[reply])
        self.assertEqual(t.board,board); self.assertEqual(t.revision,revision)
        self.call((10,20)[t.turn],THROW,revision=before.revision,ok=False)
        self.call((10,20)[t.turn^1],THROW,ok=False)

    def test_cube_rematch_and_leave(self):
        self.call(10); self.call(20); t=self.server.tables[0]
        t.phase=ROLL; t.turn=0; t.remaining=[0,0]; t.bump()
        self.call(10,OFFER); self.assertEqual(t.phase,DOUBLE)
        self.call(10,ACCEPT,ok=False)
        self.call(20,ACCEPT); self.assertEqual((t.cube,t.owner,t.phase),(2,1,ROLL))
        self.call(10,OFFER,ok=False)
        t.turn=1; t.bump(); self.call(20,OFFER); self.call(10,DROP)
        self.assertEqual((t.phase,t.winner,t.scores[1]),(WON,1,2))
        self.call(10,REMATCH); self.assertEqual(t.phase,WON)
        self.call(20,REMATCH); self.assertEqual((t.phase,t.cube,t.owner),(MOVE,1,2))
        self.assertEqual(t.scores[1],2)
        self.call(20,LEAVE); self.assertEqual((t.phase,t.winner),(LEFT,0))
        self.call(30,STATE,ok=False)
        self.call(10,LEAVE); self.call(30); self.assertEqual(self.server.tables[0].phase,WAIT)

    def test_local_seats_and_timeout(self):
        self.call(77,seat=0); self.call(77,seat=1)
        self.assertEqual(self.server.tables[0].players,[(77,0),(77,1)])
        self.now+=119; self.call(77,seat=0)
        self.now+=2; self.call(77,seat=0)
        self.assertEqual(self.server.tables[0].phase,LEFT)
        self.assertIsNone(self.server.tables[0].players[1])
        self.call(77,LEAVE,seat=0)
        self.assertEqual(self.server.tables[0].phase,WAIT)

    def test_rejected_roll_retry_and_bad_frames(self):
        self.call(1,table=8); t=self.server.tables[8]
        self.assertEqual(t.players,[(1,0),'bot'])
        self.assertEqual(self.server.handle(1,b'\x09'),[])
        self.call(2,table=8,ok=False)
        # Original reply cache makes a repeated roll safe.
        t.turn=0; t.phase=ROLL; t.bump()
        data,request,reply=self.call(1,THROW,table=8)
        self.now+=.3; self.assertEqual(self.server.handle(1,request),[reply])
        self.assertEqual(data[11:15],bytes(t.dice+t.remaining))
        self.call(1,THROW,table=8,ok=False)

    def test_full_two_human_games_and_rule_parity(self):
        oracle_path=os.environ.get('BG_RULES_ORACLE')
        oracle=subprocess.Popen([oracle_path],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True) if oracle_path else None
        positions=0
        try:
            for game in range(12):
                self.server=BackgammonAdapter(clock=lambda:self.now,die=lambda:self.rng.randrange(1,7))
                self.call(10); self.call(20)
                t=self.server.tables[0]
                for turn in range(1000):
                    uid=(10,20)[t.turn]
                    if t.phase==ROLL:self.call(uid,THROW)
                    trial=copy.deepcopy(t); moves=[]
                    while True:
                        legal=trial.legal()
                        if oracle:
                            raw=bytes(trial.board[0]+trial.board[1]+[trial.turn]+trial.dice+trial.remaining)
                            oracle.stdin.write(raw.hex()+'\n'); oracle.stdin.flush()
                            fields=oracle.stdout.readline().split()
                            expected={tuple(map(int,x.split(','))) for x in fields[1:]}
                            self.assertEqual(set(legal),expected)
                            self.assertEqual(len(legal),int(fields[0])); positions+=1
                        if not legal:break
                        m=self.rng.choice(legal); moves.append(m[:3]); trial.apply(m)
                    data,_,_=self.call(uid,TURN,moves=moves)
                    self.assertEqual(len(data),71)
                    for player in range(2):self.assertEqual(sum(t.board[player]),15)
                    self.assertTrue(all(not t.board[0][p] or not t.board[1][p] for p in range(1,25)))
                    if t.phase==WON:break
                self.assertEqual(t.phase,WON)
            if oracle:self.assertGreater(positions,1000)
        finally:
            if oracle:
                oracle.stdin.close(); oracle.wait(timeout=5); oracle.stdout.close()

    def test_server_practice_bot_full_game(self):
        self.call(100,table=8); t=self.server.tables[8]
        for i in range(1500):
            if t.phase==WON:break
            self.assertEqual(t.turn,0)
            if t.phase==ROLL:self.call(100,THROW,table=8)
            trial=copy.deepcopy(t); moves=[]
            while trial.legal():
                m=trial.legal()[0]; moves.append(m[:3]); trial.apply(m)
            self.call(100,TURN,table=8,moves=moves)
        self.assertEqual(t.phase,WON)
        self.call(100,REMATCH,table=8); self.assertIn(t.phase,(ROLL,MOVE))

if __name__=='__main__': unittest.main()
