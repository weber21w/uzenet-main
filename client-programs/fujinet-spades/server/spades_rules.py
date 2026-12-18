"""Four-player partnership Spades: 500, nil +/-100, ten bags -100."""
BID,PLAY,NEXT=2,3,4
NONE=255
def rank(c):return c%13+1 if c%13 else 14
def beats(c,b,lead):return rank(c)>rank(b) if c//13==b//13 else c//13==3 or b//13!=3 and c//13==lead
def trick_winner(cards):
    best=0
    for i in range(1,len(cards)):
        if beats(cards[i],cards[best],cards[0]//13):best=i
    return best
class Board:
    def __init__(self,seed=197,rng=None,dealer=0):self.seed=seed;self.rng=rng;self.dealer=dealer;self.round=0;self.score=[0,0];self.bags=[0,0];self.deal()
    def deal(self):
        self.round=(self.round+1)&65535;self.deck=list(range(52))
        if self.rng is not None:self.rng.shuffle(self.deck)
        else:
            for i in range(51,0,-1):self.seed=(self.seed*109+89)&65535;j=self.seed%(i+1);self.deck[i],self.deck[j]=self.deck[j],self.deck[i]
        self.leader=self.turn=(self.dealer+1)%4;self.hand=[sorted(self.deck[(p+4-self.leader)%4::4]) for p in range(4)];self.bids=[NONE]*4;self.tricks=[0]*4;self.trick=[];self.owners=[];self.last=[];self.last_owners=[];self.last_winner=NONE;self.history=[];self.hist_owners=[];self.voids=[0]*4;self.delta=[0,0];self.broken=0;self.trick_no=0;self.winner=NONE;self.phase=1
    def bid(self,p,bid):
        if self.phase!=1 or p!=self.turn or bid not in range(14) or self.bids[p]!=NONE:raise ValueError('Invalid bid')
        self.bids[p]=bid;self.turn=(p+1)%4
        if NONE not in self.bids:self.phase=2;self.turn=self.leader
    def legal(self,p,c):
        if self.phase!=2 or p!=self.turn or c not in self.hand[p]:return False
        if self.trick:
            lead=self.trick[0]//13;return c//13==lead or not any(v//13==lead for v in self.hand[p])
        return c//13!=3 or self.broken or all(v//13==3 for v in self.hand[p])
    def finish(self):
        for t in range(2):
            bid=taken=nilbags=nil=0
            for p in (t,t+2):
                if self.bids[p]:bid+=self.bids[p];taken+=self.tricks[p]
                else:nil+=100 if not self.tricks[p] else -100;nilbags+=self.tricks[p]
            extras=(taken-bid if taken>=bid else 0)+nilbags;delta=(bid*10 if taken>=bid else -bid*10)+extras+nil;bags=self.bags[t]+extras;delta-=bags//10*100;self.bags[t]=bags%10;self.delta[t]=delta;self.score[t]=max(-30000,min(30000,self.score[t]+delta))
        self.turn=NONE;self.phase=4
        if max(self.score)>=500 and self.score[0]!=self.score[1]:self.phase=5;self.winner=int(self.score[1]>self.score[0])
    def play(self,p,c):
        if not self.legal(p,c):raise ValueError('Illegal card')
        self.hand[p].remove(c)
        if self.trick and c//13!=self.trick[0]//13:self.voids[p]|=1<<(self.trick[0]//13)
        if c//13==3:self.broken=1
        self.trick.append(c);self.owners.append(p);self.history.append(c);self.hist_owners.append(p)
        if len(self.trick)==4:
            winner=self.owners[trick_winner(self.trick)];self.tricks[winner]+=1;self.last=self.trick;self.last_owners=self.owners;self.last_winner=winner;self.leader=self.turn=winner;self.trick_no+=1;self.trick=[];self.owners=[]
            if self.trick_no==13:self.finish()
        else:self.turn=(p+1)%4
    def next(self):
        if self.phase!=4:raise ValueError('Not round over')
        self.dealer=(self.dealer+1)%4;self.deal()
def bot_bid(b,p,level):
    lengths=[sum(c//13==s for c in b.hand[p]) for s in range(4)];points=spades=maximum=0
    for c in b.hand[p]:
        r,s=rank(c),c//13
        points+=4 if r==14 else (3 if lengths[s]>=2 else 1) if r==13 else 1 if r==12 and lengths[s]>=3 else 0
        if s==3:spades+=1;maximum=max(maximum,r);points+=2 if 11<=r<14 else 0
    if level and spades>=4:points+=(spades-3)*2
    if level==2 and spades>=2:points+=2*sum(not lengths[s] for s in range(3))
    if level and points<=3 and spades<=2 and maximum<=10:return 0
    return min(13,max(1,(points+2)//4))
def bot_play(b,level):
    p=b.turn;partner=(p+2)%4;winning=b.owners[trick_winner(b.trick)] if b.trick else NONE;need=sum(b.bids[q] for q in (p%2,p%2+2) if b.bids[q]);taken=sum(b.tricks[q] for q in (p%2,p%2+2) if b.bids[q]);best=None;highest=-32767
    for c in b.hand[p]:
        if not b.legal(p,c):continue
        if not level:return c
        r=rank(c);strength=r+20*(c//13==3);wins=not b.trick or beats(c,b.trick[trick_winner(b.trick)],b.trick[0]//13)
        if b.bids[p]==0 and b.tricks[p]==0:score=-300-strength if wins else 300+strength
        elif b.bids[partner]==0 and b.tricks[partner]==0:score=200+strength if wins else -strength
        elif taken>=need:score=-strength if wins else 200+strength
        elif winning==partner:score=-strength if wins else 300-strength
        elif not b.trick:score=r*4-20*(c//13==3)
        else:score=200-strength if wins else -strength
        if level==2 and not b.trick and c//13!=3:score-=30*sum(q%2!=p%2 and b.voids[q]&(1<<(c//13))!=0 for q in range(4))
        if best is None or score>highest:best=c;highest=score
    return best
