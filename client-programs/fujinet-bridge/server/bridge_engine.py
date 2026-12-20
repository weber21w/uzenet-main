"""Four-human contract bridge: four deals with duplicate-style Chicago scoring."""
import random
import struct
import time
VERSION=12
STATE,CALL,PLAY_CARD,READY,LEAVE=range(1,6)
WAIT,AUCTION,PLAYING,DEAL_OVER,MATCH_OVER,LEFT=range(6)
PASS,DOUBLE,REDOUBLE=0,36,37
NONE=255
STATE_BYTES=144
LEASE=180

def score_contract(level,strain,doubling,vulnerable,tricks):
    """Return six independently displayable components and positive award."""
    if level not in range(1,8) or strain not in range(5) or doubling not in range(3) or tricks not in range(14):
        raise ValueError('Invalid contract/result')
    target=level+6;under=max(0,target-tricks);mult=1<<doubling
    result=dict(contract=0,bonus=0,slam=0,insult=0,over=0,penalty=0)
    if under:
        if not doubling:penalty=under*(100 if vulnerable else 50)
        elif vulnerable:penalty=200+300*(under-1)
        else:penalty=100+200*min(under-1,2)+300*max(under-3,0)
        if doubling==2:penalty*=2
        result['penalty']=penalty
    else:
        base=level*(20 if strain<2 else 30)+(10 if strain==4 else 0)
        result['contract']=base*mult
        result['bonus']=(500 if vulnerable else 300) if base*mult>=100 else 50
        result['slam']=(750 if vulnerable else 500) if level==6 else (1500 if vulnerable else 1000) if level==7 else 0
        result['insult']=50 if doubling==1 else 100 if doubling==2 else 0
        over=tricks-target
        result['over']=over*((200 if vulnerable else 100)*(2 if doubling==2 else 1) if doubling else (20 if strain<2 else 30))
    result['total']=sum(result.values());return result

class Table:
    def __init__(self):
        self.players=[None]*4;self.phase=WAIT;self.board=0;self.dealer=0;self.turn=NONE
        self.revision=0;self.vulnerability=0;self.hands=[[] for _ in range(4)]
        self.auction=[];self.bid=0;self.bidder=NONE;self.doubling=0;self.passes=0
        self.first=[[NONE]*5 for _ in range(2)]
        self.declarer=self.dummy=NONE;self.exposed=False;self.trick=[];self.last=[];self.last_winner=NONE
        self.tricks=[0,0];self.scores=[0,0];self.awards=[0,0];self.ready=0;self.winners=0
        self.breakdown=dict(contract=0,bonus=0,slam=0,insult=0,over=0,penalty=0,total=0)
        self.history=[[0,0] for _ in range(4)];self.passed_out=False
    def bump(self):self.revision=(self.revision+1)&65535
    def deal(self,rng,new_match=False):
        if new_match:self.board=0;self.scores=[0,0];self.history=[[0,0] for _ in range(4)]
        self.board+=1;self.dealer=(self.board-1)%4;self.vulnerability=(0,1,2,3)[self.board-1]
        deck=list(range(52));rng.shuffle(deck);self.hands=[sorted(deck[p::4]) for p in range(4)]
        self.phase=AUCTION;self.turn=self.dealer;self.auction=[];self.bid=0;self.bidder=NONE
        self.doubling=self.passes=0;self.first=[[NONE]*5 for _ in range(2)]
        self.declarer=self.dummy=NONE;self.exposed=False;self.trick=[];self.last=[];self.last_winner=NONE
        self.tricks=[0,0];self.awards=[0,0];self.ready=self.winners=0;self.passed_out=False
        self.breakdown={key:0 for key in self.breakdown};self.bump()
    def legal_calls(self,player):
        if self.phase!=AUCTION or player!=self.turn:return []
        calls=[PASS]+list(range(self.bid+1,36))
        if self.bid:
            if self.doubling==0 and player%2!=self.bidder%2:calls.append(DOUBLE)
            if self.doubling==1 and player%2==self.bidder%2:calls.append(REDOUBLE)
        return calls
    def call(self,player,code):
        if code not in self.legal_calls(player):raise ValueError('Illegal call')
        self.auction.append((player,code))
        if code==PASS:self.passes+=1
        else:
            self.passes=0
            if code<36:
                self.bid=code;self.bidder=player;self.doubling=0;strain=(code-1)%5
                if self.first[player%2][strain]==NONE:self.first[player%2][strain]=player
            else:self.doubling=1 if code==DOUBLE else 2
        self.bump()
        if self.passes==(3 if self.bid else 4):
            if not self.bid:self.passed_out=True;self.finish();return
            self.declarer=self.first[self.bidder%2][(self.bid-1)%5];self.dummy=(self.declarer+2)%4
            self.phase=PLAYING;self.turn=(self.declarer+1)%4
        else:self.turn=(player+1)%4
    def actor(self):
        if self.phase not in (AUCTION,PLAYING):return NONE
        return self.declarer if self.phase==PLAYING and self.turn==self.dummy else self.turn
    def legal_cards(self,hand):
        if self.phase!=PLAYING or hand!=self.turn:return []
        cards=self.hands[hand]
        if self.trick:
            suit=self.trick[0][1]//13;following=[c for c in cards if c//13==suit]
            if following:return following
        return cards[:]
    def play(self,player,card):
        if self.phase!=PLAYING or player!=self.actor() or card not in self.legal_cards(self.turn):raise ValueError('Illegal card or controller')
        hand=self.turn;self.hands[hand].remove(card);self.trick.append((hand,card));self.exposed=True
        self.turn=(hand+1)%4;self.bump()
        if len(self.trick)==4:
            lead=self.trick[0][1]//13;trump=(self.bid-1)%5
            winner=max(self.trick,key=lambda pair:(2 if pair[1]//13==trump else 1 if pair[1]//13==lead else 0,pair[1]%13))[0]
            self.tricks[winner%2]+=1;self.last=self.trick[:];self.last_winner=winner
            self.trick=[];self.turn=winner;self.bump()
            if sum(self.tricks)==13:self.finish()
    def finish(self):
        if not self.passed_out:
            team=self.declarer%2;level=(self.bid-1)//5+1;strain=(self.bid-1)%5
            self.breakdown=score_contract(level,strain,self.doubling,bool(self.vulnerability&(1<<team)),self.tricks[team])
            recipient=team^int(self.breakdown['penalty']>0)
            self.awards[recipient]=self.breakdown['total'];self.scores[recipient]+=self.breakdown['total']
        self.history[self.board-1]=self.awards[:];self.turn=NONE;self.ready=0
        self.phase=MATCH_OVER if self.board==4 else DEAL_OVER
        if self.phase==MATCH_OVER:self.winners=sum(1<<team for team,n in enumerate(self.scores) if n==max(self.scores))
        self.bump()
    def snapshot(self,player,page=0):
        s=bytearray([NONE]*STATE_BYTES);actor=self.actor()
        s[:20]=bytes([self.phase,player,self.turn,actor,self.dealer,self.board,self.vulnerability,self.bid,self.doubling,
                      self.revision&255,self.revision>>8,self.declarer,self.dummy,int(self.exposed),self.ready,
                      sum(1<<p for p,k in enumerate(self.players) if k is not None),*self.tricks,len(self.trick),self.last_winner])
        s[20:24]=struct.pack('<2H',*self.scores);s[24:28]=struct.pack('<2H',*self.awards)
        for i,key in enumerate(('contract','bonus','slam','insult','over','penalty')):s[28+2*i:30+2*i]=struct.pack('<H',self.breakdown[key])
        team=self.declarer%2 if self.declarer!=NONE else 0;level=(self.bid-1)//5+1 if self.bid else 0
        s[40]=NONE if self.passed_out or self.phase not in (DEAL_OVER,MATCH_OVER) else team^int(self.breakdown['penalty']>0)
        s[41]=self.tricks[team];s[42]=level+6 if level else 0
        s[43]=NONE if self.passed_out or self.phase not in (DEAL_OVER,MATCH_OVER) else int(self.tricks[team]>=level+6)
        s[44:48]=bytes(map(len,self.hands))
        for i,(p,c) in enumerate(self.trick):s[48+i]=p;s[52+i]=c
        for i,(p,c) in enumerate(self.last):s[56+i]=p;s[60+i]=c
        hand=self.hands[player];s[64]=len(hand);s[65:65+len(hand)]=bytes(hand)
        dummy=self.hands[self.dummy] if self.exposed else []
        s[78]=len(dummy);s[79:79+len(dummy)]=bytes(dummy)
        legal=self.legal_cards(self.turn) if actor==player and self.phase==PLAYING else []
        own_mask=sum(1<<i for i,c in enumerate(hand) if c in legal) if self.turn==player else 0
        dummy_mask=sum(1<<i for i,c in enumerate(dummy) if c in legal) if self.turn==self.dummy and actor==player else 0
        s[92:96]=struct.pack('<2H',own_mask,dummy_mask)
        s[96:101]=sum(1<<c for c in self.legal_calls(player)).to_bytes(5,'little')
        total=len(self.auction);page=min(page,max(0,(total-1)//8));end=total-page*8;start=max(0,end-8)
        s[101:105]=struct.pack('<HBB',total,page,end-start)
        for i,(p,c) in enumerate(self.auction[start:end]):s[105+2*i]=p;s[106+2*i]=c
        s[121:137]=struct.pack('<8H',*(n for scores in self.history for n in scores))
        s[137:144]=bytes([self.winners,int(self.passed_out),self.passes,0,0,0,0]);return bytes(s)

class BridgeEngine:
    def __init__(self,clock=time.monotonic,rng=None):
        self.clock=clock;self.rng=rng or random.SystemRandom();self.tables=[Table() for _ in range(8)];self.clients={};self.seen={}
    def remove(self,key):
        self.seen.pop(key,None)
        for n,t in enumerate(self.tables):
            if key not in t.players:continue
            t.players[t.players.index(key)]=None;t.ready=0
            if not any(p is not None for p in t.players):self.tables[n]=Table()
            else:
                if t.phase!=WAIT:t.phase=LEFT
                t.turn=NONE;t.bump()
    def handle(self,uid,request):
        if len(request)!=12 or request[0]!=VERSION or request[2]>3:return []
        _,seq,seat,op,number,lo,hi,count,a,b,c,pad=request;key=(uid,seat);now=self.clock()
        for old,seen in list(self.seen.items()):
            if now-seen>=LEASE:self.remove(old)
        self.clients={k:v for k,v in self.clients.items() if now-v[0]<LEASE};prior=self.clients.get(key)
        if prior and prior[1]==request:
            if key in self.seen:self.seen[key]=now
            return prior[2]
        status=0;data=b''
        try:
            if op not in range(1,6) or number>=8 or pad or b or c:raise ValueError('Bad operation')
            if op==STATE:
                if count>1 or (not count and a) or a>39:raise ValueError('Bad auction page')
            elif (op in (CALL,PLAY_CARD) and count!=1) or (op not in (CALL,PLAY_CARD) and (count or a)):raise ValueError('Bad arguments')
            if prior and now-prior[0]<.2:raise ValueError('Rate limit')
            if key not in self.clients and len(self.clients)>=128:raise ValueError('Capacity')
            current=next((i for i,t in enumerate(self.tables) if key in t.players),None)
            if current is not None and current!=number:raise ValueError('Leave first')
            t=self.tables[number]
            if op==LEAVE:self.remove(key)
            else:
                if key not in t.players:
                    if op!=STATE or t.phase!=WAIT or None not in t.players:raise ValueError('Unavailable table')
                    t.players[t.players.index(None)]=key;t.bump()
                    if all(p is not None for p in t.players):t.deal(self.rng,True)
                player=t.players.index(key);self.seen[key]=now
                if op!=STATE:
                    if (lo|(hi<<8))!=t.revision:raise ValueError('Stale revision')
                    if op==CALL:t.call(player,a)
                    elif op==PLAY_CARD:t.play(player,a)
                    elif op==READY:
                        if t.phase not in (DEAL_OVER,MATCH_OVER):raise ValueError('Not between deals')
                        t.ready|=1<<player;t.bump()
                        if t.ready==15:t.deal(self.rng,t.phase==MATCH_OVER)
                data=t.snapshot(player,a if op==STATE else 0)
        except ValueError:status=1
        frames=[bytes([VERSION,seq,seat,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,bytes(request),frames)
        return frames
