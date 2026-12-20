"""40-piece hidden-rank strategy. Public combat memory and a 200-quiet-ply draw."""
ARMY=(1,8,5,4,4,4,3,2,1,1,6,1)
MOVE,SWAP,RANDOMIZE,READY=2,3,8,4
NONE=255
def lake(z):return z//10 in (4,5) and z%10 in (2,3,6,7)
def owner(v):return (v>>4)&1
def home(p,z):return 0<=z<100 and (z<40 if p else z>=60)
def fight(a,d):return 1 if d==12 or d==11 and a==3 or a==1 and d==10 else 0 if d==11 else 2 if a==d else int(a>d)
def view(v,p,finished=False):return v if not v or finished or owner(v)==p or v&32 else (v&112)|15
class Board:
    def __init__(self,seed=197,rng=None):
        self.board=[0]*100;self.frm=[NONE]*2;self.to=[NONE]*2;self.repeat=[0]*2;self.turn=0;self.winner=NONE;self.phase=1;self.ready=0;self.battle=[NONE]*6;self.moves=0;self.quiet=0;self.seed=seed
        self.deploy(0,rng);self.deploy(1,rng)
    def deploy(self,p,rng=None):
        bag=[k for k,n in enumerate(ARMY,1) for _ in range(n)]
        if rng is not None:rng.shuffle(bag)
        else:
            for i in range(39,0,-1):self.seed=(self.seed*109+89)&65535;j=self.seed%(i+1);bag[i],bag[j]=bag[j],bag[i]
        if rng is not None:back=(0 if p else 30)+rng.randrange(10)
        else:self.seed=(self.seed*109+89)&65535;back=(0 if p else 30)+self.seed%10
        flag=bag.index(12);bag[flag],bag[back]=bag[back],bag[flag]
        self.board[(0 if p else 60):(40 if p else 100)]=[v|(p<<4) for v in bag]
    def swap(self,p,a,b):
        if self.phase!=1 or self.ready&(1<<p) or not home(p,a) or not home(p,b):raise ValueError('Locked setup')
        self.board[a],self.board[b]=self.board[b],self.board[a]
    def ready_player(self,p):
        if self.phase!=1 or self.ready&(1<<p):raise ValueError('Already ready')
        self.ready|=1<<p
        if self.ready==3:
            self.phase=2;self.turn=0
            if not self.has_move(0):self.winner=1;self.phase=3
    def legal(self,p,a,b):
        if self.phase!=2 or p not in (0,1) or a not in range(100) or b not in range(100) or a==b or lake(b):return False
        v,w=self.board[a],self.board[b];rank=v&15
        if not v or owner(v)!=p or rank in (11,12,15) or w and owner(w)==p:return False
        if self.frm[p]==b and self.to[p]==a and self.repeat[p]>=3:return False
        ar,ac=divmod(a,10);br,bc=divmod(b,10)
        if ar==br:step=1 if bc>ac else -1
        elif ac==bc:step=10 if br>ar else -10
        else:return False
        if rank!=2 and a+step!=b:return False
        return all(not lake(z) and not self.board[z] for z in range(a+step,b,step))
    def has_move(self,p):return any(self.legal(p,a,b) for a,v in enumerate(self.board) if v and owner(v)==p for b in range(100))
    def move(self,a,b):
        p=self.turn
        if not self.legal(p,a,b):raise ValueError('Illegal move')
        v,w=self.board[a],self.board[b];rank=v&15;self.repeat[p]=self.repeat[p]+1 if self.frm[p]==b and self.to[p]==a else 1;self.frm[p],self.to[p]=a,b;self.board[a]=0;v|=64
        if rank==2 and abs(a-b) not in (1,10):v|=32
        if w:
            result=fight(rank,w&15);self.battle=[a,b,rank,w&15,result,p];self.board[b]=v|32 if result==1 else w|32 if result==0 else 0;self.quiet=0
            if w&15==12:self.winner=p;self.phase=3
        else:self.board[b]=v;self.quiet+=1
        self.moves=(self.moves+1)&65535
        if self.phase==2:
            self.turn^=1
            if not self.has_move(self.turn):self.winner=p;self.phase=3
            elif self.quiet>=200:self.winner=2;self.phase=3
def choose_bot(b,level,seed=197):
    best=None;scorebest=-32767;p=b.turn
    for a,v in enumerate(b.board):
        if not v or owner(v)!=p:continue
        for dst in range(100):
            if not b.legal(p,a,dst):continue
            rank=v&15;target=view(b.board[dst],p);enemy=target&15;seed=(seed*109+89)&65535;score=seed&31
            if level:
                seed=(seed*109+89)&65535;score=((dst//10-a//10) if p else (a//10-dst//10))*7+(seed&7)-12*(dst==b.frm[p])
                if target:
                    if enemy==15:score+=40+rank*3 if target&64 else 50-rank*3+(25 if rank==3 else 0)
                    else:result=fight(rank,enemy);score+=30000 if enemy==12 else 120+enemy*12 if result==1 else 40+enemy*4 if result==2 else -200-rank*8
                if level==2:
                    for z,w in enumerate(b.board):
                        if w and owner(w)!=p and ((z//10==dst//10 and abs(z-dst)==1) or (z%10==dst%10 and abs(z-dst)==10)):
                            e=view(w,p)&15
                            if e!=15 and e<11 and fight(e,rank)==1:score-=50+rank*5
            if best is None or score>scorebest:best=[a,dst];scorebest=score
    return best,seed
