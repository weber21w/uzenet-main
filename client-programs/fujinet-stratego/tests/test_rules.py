import sys,unittest,random,subprocess,copy
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from stratego_rules import *
def packed(b):return bytes([*b.board,*b.frm,*b.to,*b.repeat,b.turn,b.winner,b.phase,b.ready,*b.battle])+b.moves.to_bytes(2,'little')+b.quiet.to_bytes(2,'little')
def record(b,op,args):return bytes([op])+packed(b)+bytes(args)+bytes(3-len(args))
def packet(seq,op=1,table=0,rev=0,args=(),slot=0):return bytes([17,seq&255,slot,op,table,rev&255,rev>>8,len(args),*args,*([0]*(3-len(args))),0])
def native(records):
    exe=ROOT/'default/rules-check.exe';src=ROOT/'tests/rules_check.c'
    if not exe.exists() or exe.stat().st_mtime<max(src.stat().st_mtime,(ROOT/'rules.h').stat().st_mtime):subprocess.run(['C:/mingw32/bin/gcc.exe','-O2','-std=c99',str(src),'-o',str(exe)],check=True)
    data=subprocess.run([str(exe)],input=b''.join(records),stdout=subprocess.PIPE,check=True).stdout;assert len(data)==126*len(records)
    return [data[i:i+126] for i in range(0,len(data),126)]
def empty():
    b=Board();b.board=[0]*100;b.phase=2;b.ready=3;return b
def oracle(b,p,a,d):
    if b.phase!=2 or not 0<=a<100 or not 0<=d<100 or a==d or lake(d):return False
    v=b.board[a];w=b.board[d];rank=v&15
    if not v or owner(v)!=p or rank in (11,12,15) or w and owner(w)==p:return False
    if (d,a)==(b.frm[p],b.to[p]) and b.repeat[p]>=3:return False
    ay,ax=divmod(a,10);dy,dx=divmod(d,10)
    if ay!=dy and ax!=dx:return False
    distance=abs(ay-dy)+abs(ax-dx)
    if rank!=2 and distance!=1:return False
    sy=(dy>ay)-(dy<ay);sx=(dx>ax)-(dx<ax)
    return all(not lake((ay+i*sy)*10+ax+i*sx) and not b.board[(ay+i*sy)*10+ax+i*sx] for i in range(1,distance))
class RulesTests(unittest.TestCase):
    def test_armies_deploy_and_ready(self):
        self.assertEqual(sum(ARMY),40);records=[];expect=[]
        for seed in (0,1,197,2026,65535):
            b=Board(seed);records.append(record(b,0,[0,seed&255,seed>>8]));expect.append(packed(b))
            for p in (0,1):self.assertEqual([sum(v&15==r and owner(v)==p for v in b.board if v) for r in range(1,13)],list(ARMY))
            before=copy.deepcopy(b);b.swap(0,60,99);self.assertEqual(b.board[99],before.board[60]);b.ready_player(0)
            with self.assertRaises(ValueError):b.swap(0,60,99)
            b.ready_player(1);self.assertIn(b.phase,(2,3))
        for out,want in zip(native(records),expect):self.assertEqual(out[:120],want)
    def test_combat_exceptions_and_flag(self):
        self.assertEqual((fight(1,10),fight(10,1),fight(3,11),fight(4,11),fight(5,5)),(1,1,1,0,2))
        records=[];expect=[]
        for a in range(1,11):
            for d in range(1,13):
                b=empty();b.board[60]=a;b.board[50]=d|16;b.board[9]=18;b.board[90]=12;b.board[80]=2
                records.append(record(b,2,[60,50]));b.move(60,50);expect.append(packed(b))
                self.assertEqual(b.battle[2:5],[a,d,fight(a,d)])
                if d==12:self.assertEqual((b.winner,b.phase),(0,3))
        for out,want in zip(native(records),expect):self.assertEqual(out[120],1);self.assertEqual(out[:120],want)
    def test_scout_lakes_reveal_shuttle_and_draw(self):
        b=empty();b.board[60]=2;b.board[9]=18;b.board[90]=12;b.board[0]=28
        self.assertTrue(b.legal(0,60,62));self.assertFalse(b.legal(0,60,52));b.board[62]=2;self.assertFalse(b.legal(0,62,32));self.assertTrue(b.legal(0,60,10));b.move(60,10);self.assertTrue(b.board[10]&32)
        b=empty();b.board[60]=4;b.board[9]=18;b.board[90]=12;b.board[0]=28;b.frm[0]=60;b.to[0]=61;b.repeat[0]=3;b.board[61]=b.board[60];b.board[60]=0;self.assertFalse(b.legal(0,61,60));self.assertTrue(b.legal(0,61,51))
        b=empty();b.board[60]=4;b.board[9]=18;b.quiet=199;rec=record(b,2,[60,50]);b.move(60,50);self.assertEqual((b.winner,b.phase),(2,3));self.assertEqual(native([rec])[0][:120],packed(b))
    def test_native_random_positions_and_independent_oracle(self):
        rng=random.Random(812);records=[];wants=[]
        for _ in range(25):
            b=empty()
            for z in range(100):
                if not lake(z) and rng.random()<.5:b.board[z]=rng.randint(1,12)|(rng.randrange(2)<<4)
            for _ in range(250):
                p,a,d=rng.randrange(2),rng.randrange(100),rng.randrange(100);want=oracle(b,p,a,d);self.assertEqual(b.legal(p,a,d),want);records.append(record(b,1,[p,a,d]));wants.append(want)
        for out,want in zip(native(records),wants):self.assertEqual(bool(out[120]),want)
    def test_bots_parity_hidden_rank_invariance_and_complete_game(self):
        records=[];expected=[];b=Board(197);b.ready_player(0);b.ready_player(1);seed=197;turns=0
        while b.phase==2 and turns<1000:
            level=turns%3;records.append(record(b,9,[level,seed&255,seed>>8]));args,seed=choose_bot(b,level,seed);expected.append(('bot',args,seed))
            if args is None:break
            records.append(record(b,2,args));b.move(*args);expected.append(('game',packed(b),0));turns+=1
        for out,(kind,want,seed) in zip(native(records),expected):
            if kind=='bot':self.assertEqual(bool(out[120]),want is not None);self.assertEqual(list(out[121:123]) if want else None,want);self.assertEqual(int.from_bytes(out[124:126],'little'),seed)
            else:self.assertEqual(out[:120],want)
        self.assertEqual(b.phase,3);print('Complete mixed-level bot game:',turns,'plies; winner',b.winner)
        a=Board(456);a.ready_player(0);a.ready_player(1);c=copy.deepcopy(a);unknown=[z for z,v in enumerate(c.board) if v and owner(v)!=c.turn and not v&32];values=[c.board[z] for z in unknown];values.reverse()
        for z,v in zip(unknown,values):c.board[z]=v
        for level in range(3):self.assertEqual(choose_bot(a,level,42),choose_bot(c,level,42))
if __name__=='__main__':unittest.main()
