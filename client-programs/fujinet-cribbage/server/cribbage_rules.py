"""Standard two-player 121-point cribbage with automatic counting, no muggins."""
DISCARD,PLAY,NEXT,GO=2,3,4,8
NONE=255
def rank(c):return c%13+1
def value(c):return min(rank(c),10)
def count(hand,cut,crib=False):
    a=list(hand)+[cut];r=list(map(rank,a));parts=[0]*5;runs=[]
    for mask in range(1,32):
        cards=[a[i] for i in range(5) if mask&(1<<i)];rr=[rank(c) for c in cards]
        if sum(map(value,cards))==15:parts[0]+=2
        if len(rr)>=3 and len(set(rr))==len(rr) and max(rr)-min(rr)==len(rr)-1:runs.append(len(rr))
    parts[1]=2*sum(r[i]==r[j] for i in range(5) for j in range(i+1,5))
    if runs:longest=max(runs);parts[2]=longest*runs.count(longest)
    if len({c//13 for c in hand})==1:
        if cut//13==hand[0]//13:parts[3]=5
        elif not crib:parts[3]=4
    parts[4]=sum(rank(c)==11 and c//13==cut//13 for c in hand)
    return sum(parts),parts
def peg_points(seq,total):
    pair=1
    while pair<len(seq) and rank(seq[-1-pair])==rank(seq[-1]):pair+=1
    run=0
    for n in range(len(seq),2,-1):
        rr=list(map(rank,seq[-n:]))
        if len(set(rr))==n and max(rr)-min(rr)==n-1:run=n;break
    return [2 if total in (15,31) else 0,pair*(pair-1),run]
class Board:
    def __init__(self,seed=197,rng=None,dealer=0):
        self.seed=seed;self.rng=rng;self.score=[0,0];self.rear=[0,0];self.dealer=dealer;self.round=0;self.event=[0]*4;self.deal()
    def deal(self):
        self.round=(self.round+1)&65535;self.deck=list(range(52))
        if self.rng is not None:self.rng.shuffle(self.deck)
        else:
            for i in range(51,0,-1):self.seed=(self.seed*109+89)&65535;j=self.seed%(i+1);self.deck[i],self.deck[j]=self.deck[j],self.deck[i]
        self.hand=[[],[]]
        for i in range(6):
            for k in range(2):self.hand[(self.dealer^1)^k].append(self.deck[2*i+k])
        self.hand=[sorted(h) for h in self.hand];self.keep=[[NONE]*4 for _ in range(2)];self.crib=[NONE]*4;self.discard=[0,0];self.played=[0,0];self.seq=[];self.total=0;self.passed=0;self.last=NONE;self.history=[];self.owners=[];self.phase=1;self.turn=self.cut=self.winner=NONE;self.stage=0;self.shown=[0]*3
    def award(self,p,points,kind,detail=0):
        if not points or self.phase==5:return
        self.rear[p]=self.score[p];self.score[p]=min(121,self.score[p]+points);self.event=[p,kind,points,detail]
        if self.score[p]>=121:self.winner=p;self.phase=5
    def discard_cards(self,p,a,b):
        if self.phase!=1 or self.discard[p] or a not in range(6) or b not in range(6) or a==b:raise ValueError('Illegal discard')
        self.discard[p]=(1<<a)|(1<<b);self.crib[p*2:p*2+2]=[c for i,c in enumerate(self.hand[p]) if i in (a,b)];self.keep[p]=[c for i,c in enumerate(self.hand[p]) if i not in (a,b)]
        if all(self.discard):
            self.cut=self.deck[12];self.phase=2;self.turn=self.dealer^1
            if rank(self.cut)==11:self.award(self.dealer,2,1)
    def legal(self,p,i):return self.phase==2 and p==self.turn and i in range(4) and not self.played[p]&(1<<i) and self.keep[p][i]<52 and self.total+value(self.keep[p][i])<=31
    def can_play(self,p):return any(not self.played[p]&(1<<i) and self.keep[p][i]<52 and self.total+value(self.keep[p][i])<=31 for i in range(4))
    def remain(self,p):return self.played[p]!=15
    def show(self):self.phase=3;self.stage=0;self.turn=NONE;self.shown=[count(self.keep[self.dealer^1],self.cut)[0],count(self.keep[self.dealer],self.cut)[0],count(self.crib,self.cut,True)[0]]
    def reset(self,lead):
        self.total=0;self.seq=[];self.passed=0;self.last=NONE
        if not any(self.remain(p) for p in (0,1)):self.show()
        else:self.turn=lead if self.remain(lead) else lead^1
    def close(self):
        last=self.last
        if last<2:self.award(last,1,3)
        if self.phase!=5:self.reset(last^1 if last<2 else self.dealer^1)
    def play(self,p,index):
        if not self.legal(p,index):raise ValueError('Illegal card')
        card=self.keep[p][index];self.played[p]|=1<<index;self.seq.append(card);self.total+=value(card);self.history.append(card);self.owners.append(p);self.last=p;self.award(p,sum(peg_points(self.seq,self.total)),2,self.total)
        if self.phase==5:return
        if self.total==31:self.reset(p^1)
        elif not any(self.remain(q) for q in (0,1)):
            self.award(p,1,5)
            if self.phase!=5:self.show()
        elif not self.passed&(1<<(p^1)) and self.remain(p^1):self.turn=p^1
        elif self.remain(p):self.turn=p
        else:self.close()
    def go(self,p):
        if self.phase!=2 or self.turn!=p or self.can_play(p):raise ValueError('Playable card remains')
        self.passed|=1<<p
        if self.passed&(1<<(p^1)) or not self.remain(p^1):self.close()
        else:self.turn=p^1
    def next(self):
        if self.phase==3:
            stage=self.stage;p=self.dealer^1 if stage==0 else self.dealer;self.award(p,self.shown[stage],4,stage)
            if self.phase!=5:
                self.stage+=1
                if self.stage==3:self.phase=4
        elif self.phase==4:self.dealer^=1;self.deal()
        else:raise ValueError('Not counting')
def bot_discard(b,p,level):
    best=None;highest=-999
    for a in range(6):
        for c in range(a+1,6):
            if not level:return [a,c]
            keep=[v for i,v in enumerate(b.hand[p]) if i not in (a,c)];scores=[count(keep,cut)[0] for cut in range(52) if cut not in b.hand[p] and (level==2 or cut%4==0)];score=sum(scores)*8//len(scores);x,y=b.hand[p][a],b.hand[p][c];crib=6*(rank(x)==rank(y))+4*(value(x)==5)+4*(value(y)==5)+(x//13==y//13);score+=crib if p==b.dealer else -crib
            if best is None or score>highest:best=[a,c];highest=score
    return best
def bot_peg(b,level):
    best=None;highest=-999;p=b.turn
    for i in range(4):
        if not b.legal(p,i):continue
        if not level:return PLAY,[i]
        card=b.keep[p][i];total=b.total+value(card);score=sum(peg_points(b.seq+[card],total))*32-10*(total in (5,21))
        if level==2:score-=6*(total==10);score+=3*sum(j!=i and not b.played[p]&(1<<j) and rank(b.keep[p][j])==rank(card) for j in range(4))
        if best is None or score>highest:best=i;highest=score
    return (PLAY,[best]) if best is not None else (GO,[])
