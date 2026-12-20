"""Four-player classic Crazy Eights; private hands and transport-neutral rules."""
import random
import struct
import time
VERSION=11
STATE,PLAY_CARD,DRAW_CARD,READY,LEAVE,PASS_TURN=range(1,7)
WAIT,PLAYING,ROUND_OVER,MATCH_OVER,LEFT=range(5)
NONE=255
STATE_BYTES=96
LEASE=180

def value(card):
    rank=card%13
    return 50 if rank==6 else 1 if rank==12 else min(10,rank+2)

class Table:
    def __init__(self):
        self.players=[None]*4;self.phase=WAIT;self.turn=NONE;self.suit=NONE
        self.round=0;self.dealer=3;self.revision=0;self.stock=[];self.discard=[]
        self.hands=[[] for _ in range(4)];self.scores=[0]*4;self.penalties=[0]*4
        self.ready=0;self.winner=NONE;self.winners=0;self.passes=0
    def bump(self):self.revision=(self.revision+1)&65535
    def deal(self,rng,new_match=False):
        if new_match:self.round=0;self.dealer=3;self.scores=[0]*4
        self.round+=1;self.dealer=(self.dealer+1)%4
        deck=list(range(52));rng.shuffle(deck)
        self.hands=[[] for _ in range(4)]
        for _ in range(5):
            for i in range(1,5):self.hands[(self.dealer+i)%4].append(deck.pop())
        for hand in self.hands:hand.sort()
        # An initial eight is buried; it does not choose a suit or lose a turn.
        while deck[-1]%13==6:deck.insert(0,deck.pop())
        self.discard=[deck.pop()];self.stock=deck;self.suit=self.discard[-1]//13
        self.turn=(self.dealer+1)%4;self.phase=PLAYING
        self.penalties=[0]*4;self.ready=self.winners=self.passes=0;self.winner=NONE;self.bump()
    def legal(self,player):
        if self.phase!=PLAYING or self.turn!=player:return []
        top=self.discard[-1]
        return [c for c in self.hands[player] if c%13==6 or c//13==self.suit or (top%13!=6 and c%13==top%13)]
    def finish(self,winner):
        self.winner=winner;self.turn=NONE
        self.penalties=[sum(value(c) for c in h) for h in self.hands]
        if winner!=NONE:self.scores[winner]=min(65535,self.scores[winner]+sum(self.penalties))
        self.phase=MATCH_OVER if max(self.scores)>=200 else ROUND_OVER
        if self.phase==MATCH_OVER:self.winners=sum(1<<p for p,n in enumerate(self.scores) if n==max(self.scores))
        self.ready=sum(1<<p for p,key in enumerate(self.players) if key=='bot');self.bump()
    def play(self,player,card,suit):
        if card not in self.legal(player):raise ValueError('Illegal card')
        if card%13==6:
            if suit not in range(4):raise ValueError('Choose a suit')
        elif suit!=NONE:raise ValueError('Only eights declare suits')
        self.hands[player].remove(card);self.discard.append(card)
        self.suit=suit if card%13==6 else card//13;self.passes=0;self.bump()
        if not self.hands[player]:self.finish(player)
        else:self.turn=(player+1)%4
    def draw(self,player):
        if self.phase!=PLAYING or self.turn!=player or not self.stock:raise ValueError('Cannot draw')
        self.hands[player].append(self.stock.pop());self.hands[player].sort();self.passes=0;self.bump()
        # Drawing never silently ends a turn. The player can play or draw again.
    def pass_turn(self,player):
        if self.phase!=PLAYING or self.turn!=player or self.stock or self.legal(player):raise ValueError('Cannot pass')
        self.passes+=1;self.turn=(player+1)%4;self.bump()
        if self.passes==4:self.finish(NONE)  # Blocked round: no points awarded.
    def bots(self):
        for _ in range(256):
            if self.phase!=PLAYING or self.players[self.turn]!='bot':return
            p=self.turn;legal=self.legal(p)
            if legal:
                ordinary=[c for c in legal if c%13!=6]
                card=max(ordinary or legal,key=value)
                suit=max(range(4),key=lambda s:sum(c//13==s and c%13!=6 for c in self.hands[p])) if card%13==6 else NONE
                self.play(p,card,suit)
            elif self.stock:self.draw(p)
            else:self.pass_turn(p)
        raise AssertionError('Bot progression did not terminate')
    def snapshot(self,player):
        s=bytearray([NONE]*STATE_BYTES)
        s[:20]=bytes([self.phase,player,self.turn,self.suit,self.discard[-1] if self.discard else NONE,
                     self.round&255,(self.round>>8)&255,len(self.stock),self.ready,
                     self.revision&255,self.revision>>8,*map(len,self.hands),
                     sum(1<<p for p,k in enumerate(self.players) if k is not None and k!='bot'),
                     self.winner,self.winners,self.dealer,self.passes])
        s[20:28]=struct.pack('<4H',*self.scores);s[28:36]=struct.pack('<4H',*self.penalties)
        hand=self.hands[player];s[36]=len(hand);s[37:37+len(hand)]=bytes(hand)
        mask=sum(1<<i for i,c in enumerate(hand) if c in self.legal(player))
        s[89:96]=mask.to_bytes(7,'little');return bytes(s)

class CrazyEngine:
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
            if op not in range(1,7) or number>=8 or pad or c:raise ValueError('Bad operation')
            if (op==PLAY_CARD and count!=2) or (op!=PLAY_CARD and (count or a or b)):raise ValueError('Bad arguments')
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
                    if op==PLAY_CARD:t.play(player,a,b)
                    elif op==DRAW_CARD:t.draw(player)
                    elif op==PASS_TURN:t.pass_turn(player)
                    elif op==READY:
                        if t.phase not in (ROUND_OVER,MATCH_OVER):raise ValueError('No round to start')
                        t.ready|=1<<player;t.bump()
                        if t.ready==15:t.deal(self.rng,t.phase==MATCH_OVER)
                t.bots();data=t.snapshot(player)
        except ValueError:status=1
        frames=[bytes([VERSION,seq,seat,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,bytes(request),frames)
        return frames
