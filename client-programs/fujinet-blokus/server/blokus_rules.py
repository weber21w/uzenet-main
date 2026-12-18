"""Classic four-color Blokus. Original implementation; generated free polyominoes."""
import json
from pathlib import Path
FORMS=json.loads(Path(__file__).with_name('pieces.json').read_text())
SIZES=[len(s[0]) for s in FORMS]
PLACE,PASS,NONE=2,3,255
def mask_for(n):return 15
class Board:
    def __init__(self,n=4,starter=0):
        self.grid=[0]*400;self.used=[0]*4;self.last=[NONE]*4;self.passed=0;self.turn=0;self.mask=15;self.winner=NONE
    def get(self,r,c):return self.grid[r*20+c] if 0<=r<20 and 0<=c<20 else 0
    def edge(self,p,r,c):return any(self.get(r+dy,c+dx)==p+1 for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)))
    def corner(self,p,r,c):return any(self.get(r+dy,c+dx)==p+1 for dx,dy in ((1,1),(-1,1),(1,-1),(-1,-1)))
    def legal(self,p,k,o,r,c):
        if p not in range(4) or k not in range(21) or o not in range(8) or self.passed&(1<<p) or self.used[p]&(1<<k):return False
        touch=False
        for dx,dy in FORMS[k][o]:
            y,x=r+dy,c+dx
            if not 0<=y<20 or not 0<=x<20 or self.get(y,x) or self.edge(p,y,x):return False
            touch|=(y==(19 if p>=2 else 0) and x==(19 if p in (1,2) else 0)) if self.last[p]==NONE else self.corner(p,y,x)
        return touch
    def candidates(self):
        p=self.turn
        frontier=[(z//20,z%20) for z in range(400) if not self.grid[z] and not self.edge(p,z//20,z%20) and (((z//20,z%20)==((19 if p>=2 else 0),(19 if p in (1,2) else 0))) if self.last[p]==NONE else self.corner(p,z//20,z%20))]
        for k in reversed(range(21)):
            if self.used[p]&(1<<k):continue
            for o in range(8):
                for y,x in frontier:
                    for dx,dy in FORMS[k][o]:
                        r,c=y-dy,x-dx;key=(k,o,r,c)
                        if self.legal(p,k,o,r,c):yield key
    def next(self):
        if self.passed==15:
            scores=[self.score(p) for p in range(4)];self.winner=sum(1<<p for p in range(4) if scores[p]==max(scores));return
        self.turn=(self.turn+1)%4
        while self.passed&(1<<self.turn):self.turn=(self.turn+1)%4
    def apply(self,op,args):
        p=self.turn
        if self.passed==15:raise ValueError('Finished')
        if op==PLACE:
            if len(args)!=3 or args[2]>1:raise ValueError('Bad placement')
            k,o=divmod(args[0],8);z=args[1]+256*args[2];r,c=divmod(z,20)
            if not self.legal(p,k,o,r,c):raise ValueError('Illegal placement')
            for dx,dy in FORMS[k][o]:self.grid[(r+dy)*20+c+dx]=p+1
            self.used[p]|=1<<k;self.last[p]=k
        elif op==PASS:
            if args or next(self.candidates(),None) is not None:raise ValueError('Move available')
            self.passed|=1<<p
        else:raise ValueError('Unknown action')
        self.next()
    def score(self,p):
        left=sum(n for k,n in enumerate(SIZES) if not self.used[p]&(1<<k))
        return -left if left else 20 if self.last[p]==0 else 15
    def packed_board(self):return bytes(self.grid[z]|(self.grid[z+1]<<4) for z in range(0,400,2))
def choose_bot(b,level,seed,previous=NONE):
    best=None;value=-100000;p=b.turn
    for k,o,r,c in b.candidates():
        if best and SIZES[k]<SIZES[best[0]//8]:break
        seed=(seed*109+89)&65535;score=SIZES[k]*1000+(seed&7)
        for dx,dy in FORMS[k][o]:
            y,x=r+dy,c+dx;score+=38-abs(19-2*y)-abs(19-2*x)
            if level==2:score+=6*(not b.corner(p,y,x))+12*sum(b.corner(q,y,x) for q in range(4) if q!=p)
        z=r*20+c;args=[k*8+o,z&255,z>>8]
        if best is None or score>value:best=args;value=score
        if not level:break
    return ((PLACE,best) if best else (PASS,[])),seed
