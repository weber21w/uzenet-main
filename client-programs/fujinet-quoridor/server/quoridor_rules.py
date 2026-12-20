"""Transport-independent Quoridor rules and bounded bot strategy."""
from collections import deque
NONE=255
MOVE,WALL,PASS=2,3,8
def mask_for(n):return {2:5,4:15}[n]
def goal(cell,p):return cell//9==0 if p==0 else cell%9==8 if p==1 else cell//9==8 if p==2 else cell%9==0
def neighbor(a,d):
    return a-9 if d==0 and a>=9 else a+1 if d==1 and a%9<8 else a+9 if d==2 and a<72 else a-1 if d==3 and a%9 else None
class Board:
    def __init__(self,n=2,starter=0):
        self.mask=mask_for(n);self.pawn=[v if self.mask&(1<<p) else NONE for p,v in enumerate((76,36,4,44))]
        self.stock=[(10 if n==2 else 5) if self.mask&(1<<p) else 0 for p in range(4)]
        self.h=[0]*8;self.v=[0]*8;self.turn=starter;self.winner=NONE
    def pack(self):return bytes([*self.pawn,*self.stock,*self.h,*self.v,self.mask,self.turn,self.winner])
    def blocked(self,a,d):
        if neighbor(a,d) is None:return True
        r,c=divmod(a,9)
        if d in (0,2):
            if d==0:r-=1
            return bool(self.h[r]&((1<<c if c<8 else 0)|(1<<(c-1) if c else 0)))
        if d==3:c-=1
        return bool((self.v[r] if r<8 else 0)&(1<<c) or (self.v[r-1] if r else 0)&(1<<c))
    def moves(self,p):
        if p not in range(4) or not self.mask&(1<<p):return []
        a=self.pawn[p];out=[]
        for d in range(4):
            if self.blocked(a,d):continue
            b=neighbor(a,d)
            if b not in self.pawn:out.append(b)
            else:
                z=neighbor(b,d)
                if not self.blocked(b,d) and z not in self.pawn:out.append(z)
                else:
                    for k in (1,3):
                        side=(d+k)%4;z=neighbor(b,side)
                        if not self.blocked(b,side) and z not in self.pawn:out.append(z)
        return list(dict.fromkeys(out))
    def distance(self,start,p):
        queue=deque([(start,0)]);seen={start}
        while queue:
            a,n=queue.popleft()
            if goal(a,p):return n
            for d in range(4):
                if not self.blocked(a,d):
                    z=neighbor(a,d)
                    if z not in seen:seen.add(z);queue.append((z,n+1))
        return NONE
    def distances(self):return [self.distance(self.pawn[p],p) if self.mask&(1<<p) else 0 for p in range(4)]
    def wall_geometry(self,o,r,c):
        if o not in (0,1) or r not in range(8) or c not in range(8):return False
        bit=1<<c
        if not o:return not (self.h[r]&(bit|(bit>>1 if c else 0)|(bit<<1 if c<7 else 0)) or self.v[r]&bit)
        return not (self.v[r]&bit or (r and self.v[r-1]&bit) or (r<7 and self.v[r+1]&bit) or self.h[r]&bit)
    def wall_distances(self,p,o,r,c):
        if p not in range(4) or not self.mask&(1<<p) or not self.stock[p] or not self.wall_geometry(o,r,c):return None
        row=self.v if o else self.h;row[r]|=1<<c
        try:
            after=self.distances()
            return after if all(after[q]!=NONE for q in range(4) if self.mask&(1<<q)) else None
        finally:row[r]&=~(1<<c)
    def next(self):
        self.turn=(self.turn+1)%4
        while not self.mask&(1<<self.turn):self.turn=(self.turn+1)%4
    def has_action(self):
        return bool(self.moves(self.turn) or any(self.wall_distances(self.turn,o,r,c) is not None for o in range(2) for r in range(8) for c in range(8)))
    def apply(self,op,args):
        if self.winner!=NONE:raise ValueError('Finished')
        p=self.turn
        if op==MOVE:
            if len(args)!=1 or args[0] not in self.moves(p):raise ValueError('Illegal pawn move')
            self.pawn[p]=args[0]
            if goal(args[0],p):self.winner=p;return
        elif op==WALL:
            if len(args)!=3 or self.wall_distances(p,*args) is None:raise ValueError('Illegal fence')
            o,r,c=args;(self.v if o else self.h)[r]|=1<<c;self.stock[p]-=1
        elif op==PASS:
            if args or self.has_action():raise ValueError('Cannot pass')
        else:raise ValueError('Unknown action')
        self.next()
def choose_bot(board,level,seed,previous=NONE):
    p=board.turn;base=board.distances();best=-32767;action=None
    for z in board.moves(p):
        seed=(seed*109+89)&65535;score=seed&1023
        if level:
            score=(base[p]-board.distance(z,p))*64+(seed&7)
            if z==previous:score-=24 if level==2 else 8
        if goal(z,p):score=30000
        if score>best:best=score;action=(MOVE,[z])
    if board.stock[p]:
        for o in range(2):
            for r in range(8):
                for c in range(8):
                    after=board.wall_distances(p,o,r,c)
                    if after is None:continue
                    seed=(seed*109+89)&65535;score=(seed&1023)-600
                    if level:
                        pressure=extra=0
                        for q in range(4):
                            if q==p or not board.mask&(1<<q):continue
                            gain=after[q]-base[q];value=gain*((96 if base[q]<=base[p]+2 else 32) if level==2 else 80)
                            pressure=max(pressure,value);extra+=gain
                        score=pressure-(after[p]-base[p])*(112 if level==2 else 96)-(12 if level==2 else 8)+(seed&7)
                        if level==2:score+=extra*8-(20 if board.stock[p]<=2 else 0)
                    if score>best:best=score;action=(WALL,[o,r,c])
    return action or (PASS,[]),seed
