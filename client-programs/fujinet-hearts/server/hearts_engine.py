"""Authoritative four-player Hearts, independent of UzeNet or FujiNet hardware."""
import random
import struct
import time

VERSION=10
STATE,PASS_CARDS,PLAY_CARD,READY,LEAVE=range(1,6)
WAIT,PASSING,PLAYING,HAND_OVER,MATCH_OVER,LEFT=range(6)
NONE=255
STATE_BYTES=68
LEASE=180
QUEEN_SPADES=49  # card = suit*13 + rank, suits CDHS, ranks 23456789TJQKA

def points(card):return 1 if card//13==2 else 13 if card==QUEEN_SPADES else 0


class Table:
    def __init__(self):
        self.players=[None]*4;self.phase=WAIT;self.turn=NONE
        self.round=0;self.direction=0;self.broken=False;self.tricks=0;self.revision=0
        self.scores=[0]*4;self.penalties=[0]*4;self.hands=[[] for _ in range(4)]
        self.passes=[None]*4;self.trick=[];self.last=[];self.last_winner=NONE
        self.ready=0;self.winners=0

    def bump(self):self.revision=(self.revision+1)&65535

    def deal(self,rng,new_match=False):
        if new_match:self.round=0;self.scores=[0]*4
        self.round+=1;self.direction=(self.round-1)%4
        deck=list(range(52));rng.shuffle(deck)
        self.hands=[sorted(deck[p::4]) for p in range(4)]
        self.penalties=[0]*4;self.broken=False;self.tricks=0;self.trick=[];self.last=[]
        self.last_winner=NONE;self.passes=[None]*4;self.ready=self.winners=0
        self.phase=PASSING if self.direction!=3 else PLAYING
        self.turn=NONE if self.phase==PASSING else next(p for p in range(4) if 0 in self.hands[p])
        self.bump()

    def pass_cards(self,player,cards):
        if self.phase!=PASSING or self.passes[player] is not None:raise ValueError('Not passing')
        if len(cards)!=3 or len(set(cards))!=3 or any(c not in self.hands[player] for c in cards):
            raise ValueError('Pass three distinct owned cards')
        self.passes[player]=tuple(cards);self.bump()
        if all(c is not None for c in self.passes):
            result=[set(hand) for hand in self.hands];offset=(1,3,2)[self.direction]
            for p,cards in enumerate(self.passes):
                result[p].difference_update(cards);result[(p+offset)%4].update(cards)
            self.hands=[sorted(hand) for hand in result]
            self.phase=PLAYING;self.turn=next(p for p in range(4) if 0 in self.hands[p]);self.bump()

    def legal(self,player):
        if self.phase!=PLAYING or player!=self.turn:return []
        hand=self.hands[player]
        if not hand:return []
        if not self.trick:
            if self.tricks==0:return [0] if 0 in hand else []
            non_hearts=[c for c in hand if c//13!=2]
            return non_hearts if not self.broken and non_hearts else hand[:]
        suit=self.trick[0][1]//13
        following=[c for c in hand if c//13==suit]
        if following:return following
        safe=[c for c in hand if not points(c)]
        return safe if self.tricks==0 and safe else hand[:]

    def finish_hand(self):
        moon=next((p for p,n in enumerate(self.penalties) if n==26),None)
        additions=self.penalties if moon is None else [0 if p==moon else 26 for p in range(4)]
        self.scores=[min(65535,a+b) for a,b in zip(self.scores,additions)]
        self.turn=NONE;self.ready=sum(1<<p for p,key in enumerate(self.players) if key=='bot')
        self.phase=MATCH_OVER if max(self.scores)>=100 else HAND_OVER
        if self.phase==MATCH_OVER:self.winners=sum(1<<p for p,n in enumerate(self.scores) if n==min(self.scores))
        self.bump()

    def play(self,player,card):
        if card not in self.legal(player):raise ValueError('Illegal card')
        self.hands[player].remove(card);self.trick.append((player,card))
        if card//13==2:self.broken=True
        self.turn=(player+1)%4;self.bump()
        if len(self.trick)==4:
            suit=self.trick[0][1]//13
            winner=max((pair for pair in self.trick if pair[1]//13==suit),key=lambda pair:pair[1]%13)[0]
            self.penalties[winner]+=sum(points(c) for _,c in self.trick)
            self.last=self.trick[:];self.last_winner=winner;self.trick=[];self.turn=winner;self.tricks+=1
            self.bump()
            if self.tricks==13:self.finish_hand()

    def bots(self):
        if self.phase==PASSING:
            for p,key in enumerate(self.players):
                if key=='bot' and self.passes[p] is None:
                    cards=sorted(self.hands[p],key=lambda c:(c==QUEEN_SPADES,c//13==3 and c%13>=10,points(c),c%13),reverse=True)[:3]
                    self.pass_cards(p,cards)
        # At least one human is required in every live table. Stop at their turn.
        for _ in range(52):
            if self.phase!=PLAYING or self.players[self.turn]!='bot':break
            legal=self.legal(self.turn)
            if not legal:raise AssertionError('Bot has no legal move')
            if not self.trick:card=min(legal,key=lambda c:(points(c),c%13))
            elif all(c//13!=self.trick[0][1]//13 for c in legal):card=max(legal,key=lambda c:(points(c),c%13))
            else:
                high=max(c%13 for _,c in self.trick if c//13==self.trick[0][1]//13)
                low=[c for c in legal if c%13<high]
                card=max(low,key=lambda c:c%13) if low else min(legal,key=lambda c:c%13)
            self.play(self.turn,card)

    def snapshot(self,player):
        result=bytearray([NONE]*STATE_BYTES)
        result[:11]=bytes([self.phase,player,self.turn,self.direction,int(self.broken),self.round&255,(self.round>>8)&255,
                          self.tricks,len(self.trick),self.revision&255,self.revision>>8])
        result[11:15]=bytes(map(len,self.hands))
        result[15]=sum(1<<p for p,k in enumerate(self.players) if k is not None and k!='bot')
        result[16]=self.ready;result[17]=sum(1<<p for p,c in enumerate(self.passes) if c is not None)
        result[18]=self.winners;result[19]=self.last_winner
        result[20:28]=struct.pack('<4H',*self.scores);result[28:32]=bytes(self.penalties)
        for i,(p,c) in enumerate(self.trick):result[32+i]=p;result[36+i]=c
        for i,(p,c) in enumerate(self.last):result[40+i]=p;result[44+i]=c
        hand=self.hands[player];result[48]=len(hand);result[49:49+len(hand)]=bytes(hand)
        legal=self.legal(player);mask=sum(1<<i for i,c in enumerate(hand) if c in legal)
        result[62:64]=struct.pack('<H',mask)
        own_pass=self.passes[player] if self.phase==PASSING else None
        result[64]=3 if own_pass else 0
        if own_pass:result[65:68]=bytes(own_pass)
        return bytes(result)


class HeartsEngine:
    def __init__(self,clock=time.monotonic,rng=None):
        self.clock=clock;self.rng=rng or random.SystemRandom()
        self.tables=[Table() for _ in range(8)];self.clients={};self.seen={}

    def remove(self,key):
        self.seen.pop(key,None)
        for n,t in enumerate(self.tables):
            if key not in t.players:continue
            t.players[t.players.index(key)]=None;t.ready=0
            if not any(p is not None and p!='bot' for p in t.players):self.tables[n]=Table()
            else:
                if t.phase!=WAIT:t.phase=LEFT
                t.turn=NONE;t.bump()

    def handle(self,uid,request):
        if len(request)!=12 or request[0]!=VERSION or request[2]>3:return []
        _,seq,seat,op,number,lo,hi,count,a,b,c,pad=request
        key=(uid,seat);now=self.clock()
        for old,seen in list(self.seen.items()):
            if now-seen>=LEASE:self.remove(old)
        self.clients={k:v for k,v in self.clients.items() if now-v[0]<LEASE}
        prior=self.clients.get(key)
        if prior and prior[1]==request:
            if key in self.seen:self.seen[key]=now
            return prior[2]
        status=0;data=b''
        try:
            if op not in range(1,6) or number>=8 or pad:raise ValueError('Invalid operation')
            if (op==PASS_CARDS and count!=3) or (op==PLAY_CARD and (count!=1 or b or c)) or (op not in (PASS_CARDS,PLAY_CARD) and (count or a or b or c)):
                raise ValueError('Invalid arguments')
            if prior and now-prior[0]<.2:raise ValueError('Rate limit')
            if key not in self.clients and len(self.clients)>=128:raise ValueError('Capacity')
            current=next((i for i,t in enumerate(self.tables) if key in t.players),None)
            if current is not None and current!=number:raise ValueError('Leave first')
            t=self.tables[number]
            if op==LEAVE:self.remove(key)
            else:
                if key not in t.players:
                    if op!=STATE or t.phase!=WAIT or None not in t.players:raise ValueError('Unavailable table')
                    if number>=4:t.players=[key,'bot','bot','bot']
                    else:t.players[t.players.index(None)]=key
                    t.bump()
                    if all(p is not None for p in t.players):t.deal(self.rng,True)
                player=t.players.index(key);self.seen[key]=now
                if op!=STATE:
                    if (lo|(hi<<8))!=t.revision:raise ValueError('Stale revision')
                    if op==PASS_CARDS:t.pass_cards(player,[a,b,c])
                    elif op==PLAY_CARD:t.play(player,a)
                    elif op==READY:
                        if t.phase not in (HAND_OVER,MATCH_OVER):raise ValueError('No hand to start')
                        t.ready|=1<<player;t.bump()
                        if t.ready==15:t.deal(self.rng,t.phase==MATCH_OVER)
                t.bots();data=t.snapshot(player)
        except ValueError:status=1
        frames=[bytes([VERSION,seq,seat,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,bytes(request),frames)
        return frames
