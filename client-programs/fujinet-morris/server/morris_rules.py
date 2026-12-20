"""Nine Men's Morris: flying, one capture per mill-making action, exact draws."""
import copy
PLACE,MOVE,TAKE=2,3,4
PLAY,WON,NONE=1,2,255
MILLS=tuple((r*8+a,r*8+b,r*8+c) for r in range(3) for a,b,c in ((0,1,2),(2,3,4),(4,5,6),(6,7,0)))+tuple((i,i+8,i+16) for i in (1,3,5,7))
def adjacent(a,b):
    if not 0<=a<24 or not 0<=b<24 or a==b:return False
    x,y=a%8,b%8
    return ((x+1)%8==y or (y+1)%8==x) if a//8==b//8 else x==y and x%2==1 and abs(a-b)==8
class Board:
    def __init__(self):
        self.board=[0]*24;self.reserve=[9,9];self.turn=0;self.phase=PLAY;self.winner=NONE;self.capture=0;self.quiet=0;self.moves=0;self.frm=self.to=self.taken=NONE;self.history=[]
    def count(self,p):return self.board.count(p+1)
    def mill(self,z):return bool(self.board[z]) and any(z in m and all(self.board[i]==self.board[z] for i in m) for m in MILLS)
    def flying(self,p):return not any(self.reserve) and self.count(p)==3
    def can_take(self,z):
        return 0<=z<24 and self.board[z]==2-self.turn and (not self.mill(z) or all(self.mill(i) for i,v in enumerate(self.board) if v==2-self.turn))
    def legal(self,op,a,b=0):
        if self.phase!=PLAY:return False
        if self.capture:return op==TAKE and self.can_take(a)
        if op==PLACE:return 0<=a<24 and self.reserve[self.turn]>0 and not self.board[a]
        return op==MOVE and not any(self.reserve) and 0<=a<24 and 0<=b<24 and self.board[a]==self.turn+1 and not self.board[b] and (self.flying(self.turn) or adjacent(a,b))
    def has_move(self,p):return bool(self.reserve[p]) or any(self.board[a]==p+1 and not self.board[b] and (self.flying(p) or adjacent(a,b)) for a in range(24) for b in range(24))
    def end(self):
        p=self.turn;self.turn^=1;self.moves=(self.moves+1)&65535
        if not any(self.reserve) and (self.count(self.turn)<3 or not self.has_move(self.turn)):self.phase=WON;self.winner=p
        elif self.quiet>=100:self.phase=WON;self.winner=2
    def record(self):
        if self.capture or self.phase!=PLAY:return
        key=tuple(self.board)+(self.turn,)
        if not self.quiet:self.history=[]
        if self.history.count(key)>=2:self.phase=WON;self.winner=2
        self.history.append(key)
    def action(self,op,a,b=0,record=True):
        if not self.legal(op,a,b):raise ValueError('Illegal action')
        if op==TAKE:
            self.board[a]=0;self.taken=a;self.capture=0;self.quiet=0;self.end()
        else:
            if op==PLACE:self.reserve[self.turn]-=1;self.quiet=0;self.frm=NONE
            else:self.board[a]=0;self.quiet+=1;self.frm=a;a=b
            self.board[a]=self.turn+1;self.to=a;self.taken=NONE
            if self.mill(a) and self.count(self.turn^1):self.capture=1
            else:self.end()
        if record:self.record()
    def candidates(self):
        op=TAKE if self.capture else PLACE if self.reserve[self.turn] else MOVE
        return ((op,a,b) for a in range(24) for b in range(24 if op==MOVE else 1) if self.legal(op,a,b))
    def threats(self,p):return sum(sum(self.board[i]==p+1 for i in m)==2 and sum(self.board[i]==0 for i in m)==1 for m in MILLS)
    def evaluate(self,p,level):
        s=(self.count(p)-self.count(p^1))*150+self.threats(p)*24-self.threats(p^1)*30
        if level==2:
            for z,v in enumerate(self.board):
                if v:
                    n=sum(not self.board[b] and adjacent(z,b) for b in range(24));s+=n*3 if v==p+1 else -n*3
        return s
def choose_bot(g,level=1,seed=197):
    best=-32767;chosen=None;p=g.turn
    for op,a,b in g.candidates():
        seed=(seed*109+89)&65535;s=seed&63
        if level:
            t=copy.copy(g);t.board=g.board[:];t.reserve=g.reserve[:];t.action(op,a,b,record=False)
            s=t.evaluate(p,level)+(seed&7)
            if t.capture:s+=180
            if t.phase==WON:s+=20000 if t.winner==p else 0 if t.winner==2 else -20000
            if level==2 and t.capture:
                cap=-30000
                for z in range(24):
                    if t.can_take(z):
                        u=copy.copy(t);u.board=t.board[:];u.action(TAKE,z,record=False);v=u.evaluate(p,level)
                        if u.phase==WON and u.winner==p:v+=20000
                        cap=max(cap,v)
                s=cap+180+(seed&7)
        if chosen is None or s>best:best=s;chosen=(op,a,b)
    return chosen,seed
