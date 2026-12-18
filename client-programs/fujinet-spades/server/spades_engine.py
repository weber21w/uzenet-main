"""Shared four-player partnership Spades tables, protocol 19."""
import time,random,struct
from spades_rules import Board,BID,PLAY,NEXT,NONE,bot_bid,bot_play
VERSION=19
STATE,LEAVE,CONFIG,FILL_START=1,5,6,7
WAIT,BIDDING,PLAYING,ROUND,WON,LEFT=0,1,2,4,5,6
TABLE_COUNTS=(4,)*8
BOT_DELAYS=(.2,.75,2.)
class Table:
    def __init__(self,n=4,clock=time.monotonic,rng=None):
        self.n=4;self.clock=clock;self.rng=rng or random.SystemRandom();self.colors=list(range(4));self.players=[None]*4;self.board=Board();self.phase=WAIT;self.revision=0;self.botmask=0;self.difficulty=self.speed=1;self.ready=0;self.due=None
    def host(self):return next((i for i,k in enumerate(self.players) if k is not None),NONE)
    def human_mask(self):return sum(1<<i for i,k in enumerate(self.players) if k is not None)
    def human_colors(self):return self.human_mask()
    def bump(self):self.revision=(self.revision+1)&65535
    def schedule(self):self.due=self.clock()+BOT_DELAYS[self.speed] if self.phase in (BIDDING,PLAYING) and self.botmask&(1<<self.board.turn) else None
    def start(self):self.board=Board(rng=self.rng,dealer=self.rng.randrange(4));self.phase=BIDDING;self.ready=0;self.bump();self.schedule()
    def configure(self,p,mask,level,speed):
        if self.phase!=WAIT or p!=self.host() or mask&~15 or mask&self.human_mask() or level not in range(3) or speed not in range(3):raise ValueError('Invalid host setup')
        self.botmask=mask;self.difficulty=level;self.speed=speed;self.bump()
    def fill_start(self,p):
        if self.phase!=WAIT or p!=self.host():raise ValueError('Host only')
        self.botmask=15&~self.human_mask();self.start()
    def action(self,p,op,args):
        b=self.board
        if op==BID and self.phase==BIDDING and len(args)==1:b.bid(p,args[0])
        elif op==PLAY and self.phase==PLAYING and len(args)==1:b.play(p,args[0])
        elif op==NEXT and not args and self.phase in (ROUND,WON):
            self.ready|=1<<p
            if self.ready==self.human_mask():
                self.ready=0
                if self.phase==WON:self.start();return
                b.next()
        else:raise ValueError('Wrong phase or turn')
        self.phase=b.phase;self.bump();self.schedule()
    def advance(self):
        if self.due is not None and self.clock()>=self.due:
            b=self.board;p=b.turn;self.action(p,BID if self.phase==BIDDING else PLAY,[bot_bid(b,p,self.difficulty) if self.phase==BIDDING else bot_play(b,self.difficulty)])
    def snapshot(self,p):
        b=self.board;wait=self.phase==WAIT;s=bytearray(192)
        s[:14]=bytes([self.phase,p,NONE if wait else b.turn,4,15,self.ready,NONE if wait else b.winner,self.revision&255,self.revision>>8,self.human_mask(),self.botmask,self.difficulty,self.speed,self.host()])
        s[14:22]=struct.pack('<hhhh',*([0]*4 if wait else [*b.score,*b.delta]));s[22:24]=bytes([0,0] if wait else b.bags);s[24]=b.dealer;s[25]=b.leader;s[26]=b.broken;s[27]=b.trick_no;s[28:30]=struct.pack('<H',0 if wait else b.round)
        s[30:34]=bytes(4) if wait else bytes(map(len,b.hand));s[34:38]=bytes([NONE]*4 if wait else b.bids);s[38:42]=bytes(4) if wait else bytes(b.tricks);s[42]=0 if wait else len(b.trick)
        for offset,cards in ((43,[] if wait else b.trick),(47,[] if wait else b.owners),(51,[] if wait else b.last),(55,[] if wait else b.last_owners)):s[offset:offset+4]=bytes(cards+[NONE]*(4-len(cards)))
        s[59]=NONE if wait else b.last_winner;hand=[] if wait else b.hand[p];s[60:73]=bytes(hand+[NONE]*(13-len(hand)));s[73:77]=bytes(4) if wait else bytes(b.voids);s[77]=0 if wait else len(b.history)
        s[78:130]=bytes(([] if wait else b.history)+[NONE]*(52-(0 if wait else len(b.history))));s[130:182]=bytes(([] if wait else b.hist_owners)+[NONE]*(52-(0 if wait else len(b.hist_owners))))
        legal=sum(1<<i for i,c in enumerate(hand) if self.phase==PLAYING and b.legal(p,c));s[182:184]=struct.pack('<H',legal);return bytes(s)

class SpadesEngine:
    def __init__(self,clock=time.monotonic,rng=None):self.clock=clock;self.tables=[Table(n,clock,rng) for n in TABLE_COUNTS];self.clients={};self.seen={};self.bot_cursor=0
    def remove(self,key):
        self.seen.pop(key,None)
        for i,t in enumerate(self.tables):
            if key not in t.players:continue
            t.players[t.players.index(key)]=None;t.ready=0;t.due=None
            if not any(p is not None for p in t.players):self.tables[i]=Table(t.n,self.clock,t.rng)
            else:
                if t.phase!=WAIT:t.phase=LEFT
                t.bump()
    def advance(self):
        # One due bot per tick, rotating tables, bounds time under the HTTP lock.
        for step in range(8):
            i=(self.bot_cursor+step)%8;t=self.tables[i]
            if t.due is not None and self.clock()>=t.due:
                t.advance();self.bot_cursor=(i+1)%8;break
    def handle(self,uid,request):
        if len(request)!=12 or request[0]!=VERSION or request[2]>3:return []
        _,seq,slot,op,number,lo,hi,count,a,b,c,pad=request;key=(uid,slot);now=self.clock()
        for k,v in list(self.seen.items()):
            if now-v>=180:self.remove(k)
        self.clients={k:v for k,v in self.clients.items() if now-v[0]<180};prior=self.clients.get(key)
        if prior and prior[1]==request:
            if key in self.seen:self.seen[key]=now
            return prior[2]
        if number<8:self.tables[number].advance()
        data=b'';status=0
        try:
            expected={STATE:0,BID:1,PLAY:1,NEXT:0,LEAVE:0,CONFIG:3,FILL_START:0}
            if number>=8 or op not in expected or count!=expected[op] or pad or any(request[8+count:11]):raise ValueError('Bad packet')
            if prior and now-prior[0]<.2:raise ValueError('Rate limit')
            if key not in self.clients and len(self.clients)>=128:raise ValueError('Capacity')
            current=next((i for i,t in enumerate(self.tables) if key in t.players),number)
            if current!=number:raise ValueError('Leave first')
            t=self.tables[number]
            if op==LEAVE:self.remove(key)
            else:
                if key not in t.players:
                    available=[i for i,k in enumerate(t.players) if k is None and not t.botmask&(1<<t.colors[i])]
                    if op!=STATE or t.phase!=WAIT or not available:raise ValueError('Unavailable')
                    t.players[available[0]]=key;t.bump()
                    if all(p is not None for p in t.players):t.start()
                chair=t.players.index(key);p=t.colors[chair];self.seen[key]=now
                if op!=STATE:
                    if lo+(hi<<8)!=t.revision:raise ValueError('Stale revision')
                    if op in (BID,PLAY,NEXT):t.action(p,op,list(request[8:8+count]))
                    elif op==CONFIG:t.configure(p,a,b,c)
                    elif op==FILL_START:t.fill_start(p)
                data=t.snapshot(chair)
        except ValueError:status=1
        frames=[bytes([VERSION,seq,slot,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,bytes(request),frames)
        return frames
