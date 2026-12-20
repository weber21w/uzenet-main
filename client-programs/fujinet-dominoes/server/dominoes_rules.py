"""Double-six draw house rules; hidden state stays at the authority."""
TILES=[(a,b) for a in range(7) for b in range(a,7)]
PLAY,DRAW,PASS,NONE=2,3,8,255
def mask_for(n):return 5 if n==2 else 15
def left(t):return TILES[t&31][1 if t&32 else 0]
def right(t):return TILES[t&31][0 if t&32 else 1]
class Board:
    def __init__(self,n=2,seed=197,rng=None):
        self.mask=mask_for(n);self.hand=[[] for _ in range(4)];self.bag=list(range(28));self.chain=[];self.passes=0;self.winner=NONE;self.award=0;self.opening=0;self.starter=0
        if rng is not None:rng.shuffle(self.bag)
        else:
            for i in range(27,0,-1):seed=(seed*109+89)&65535;j=seed%(i+1);self.bag[i],self.bag[j]=self.bag[j],self.bag[i]
        self.seed=seed;best=-1
        for p in range(4):
            if not self.mask&(1<<p):continue
            for _ in range(7 if n==2 else 6):
                t=self.bag.pop();self.hand[p].append(t);a,b=TILES[t];value=100+a if a==b else a+b
                if value>best:best=value;self.starter=p;self.opening=t
        self.turn=self.starter
    def legal(self,p,t,side):
        if t not in range(28) or side not in (0,1) or p!=self.turn or self.winner!=NONE or t not in self.hand[p]:return False
        return t==self.opening if not self.chain else (right(self.chain[-1]) if side else left(self.chain[0])) in TILES[t]
    def has_move(self):return any(self.legal(self.turn,t,s) for t in self.hand[self.turn] for s in (0,1))
    def next(self):
        self.turn=(self.turn+1)%4
        while not self.mask&(1<<self.turn):self.turn=(self.turn+1)%4
    def pips(self,p):return sum(sum(TILES[t]) for t in self.hand[p])
    def finish(self,out=None):
        pips={p:self.pips(p) for p in range(4) if self.mask&(1<<p)};minimum=min(pips.values());wins=[p for p,n in pips.items() if n==minimum]
        self.winner=1<<out if out is not None else 1<<wins[0] if len(wins)==1 else 0
        self.award=sum(pips.values())-2*(0 if out is not None else minimum) if self.winner else 0
    def apply(self,op,args):
        if self.winner!=NONE:raise ValueError('Finished')
        p=self.turn
        if op==PLAY:
            if len(args)!=2 or not self.legal(p,*args):raise ValueError('Illegal play')
            t,side=args;a,b=TILES[t];encoded=t
            if self.chain:
                end=right(self.chain[-1]) if side else left(self.chain[0])
                if (a if side else b)!=end:encoded|=32
            if side:self.chain.append(encoded)
            else:self.chain.insert(0,encoded)
            self.hand[p].remove(t);self.passes=0
            if not self.hand[p]:self.finish(p)
            else:self.next()
        elif op==DRAW:
            if args or not self.bag or self.has_move():raise ValueError('Cannot draw')
            self.hand[p].append(self.bag.pop())
        elif op==PASS:
            if args or self.bag or self.has_move():raise ValueError('Cannot pass')
            self.passes+=1
            if self.passes==self.mask.bit_count():self.finish()
            else:self.next()
        else:raise ValueError('Unknown action')
def choose_bot(b,level,seed=197,previous=NONE):
    best=None;value=-999;p=b.turn
    for t in b.hand[p]:
        for side in (0,1):
            if not b.legal(p,t,side):continue
            a,c=TILES[t];edge=a if not b.chain else c if a==(right(b.chain[-1]) if side else left(b.chain[0])) else a
            score=(a+c)*(12 if level==2 else 16)+(12 if level==2 else 6)*(a==c)
            score+=(8 if level==2 else 2)*sum(edge in TILES[u] for u in b.hand[p] if u!=t)
            if best is None or score>value:best=[t,side];value=score
            if not level:return (PLAY,best),seed
    return ((PLAY,best) if best else (DRAW,[]) if b.bag else (PASS,[])),seed
