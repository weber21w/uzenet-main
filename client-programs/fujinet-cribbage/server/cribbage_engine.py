"""Shared private-hand cribbage tables, protocol 18."""
import time,random,struct
from cribbage_rules import Board,DISCARD,PLAY,NEXT,GO,NONE,bot_discard,bot_peg,count
VERSION=18
STATE,LEAVE,CONFIG,FILL_START=1,5,6,7
WAIT,DISCARDING,PEGGING,SHOW,ROUND,WON,LEFT=range(7)
TABLE_COUNTS=(2,)*8
BOT_DELAYS=(.2,.75,2.)
class Table:
    def __init__(self,n=2,clock=time.monotonic,rng=None):
        self.n=2;self.clock=clock;self.rng=rng or random.SystemRandom();self.colors=[0,1];self.players=[None,None];self.board=Board();self.phase=WAIT;self.revision=0;self.botmask=0;self.difficulty=self.speed=1;self.ready=0;self.due=None;self.actor=None
    def host(self):return next((i for i,k in enumerate(self.players) if k is not None),NONE)
    def human_mask(self):return sum(1<<i for i,k in enumerate(self.players) if k is not None)
    def human_colors(self):return self.human_mask()
    def bump(self):self.revision=(self.revision+1)&65535
    def schedule(self):
        b=self.board;self.actor=None
        if self.phase==DISCARDING:self.actor=next((p for p in range(2) if self.botmask&(1<<p) and not b.discard[p]),None)
        elif self.phase==PEGGING and self.botmask&(1<<b.turn):self.actor=b.turn
        self.due=self.clock()+BOT_DELAYS[self.speed] if self.actor is not None else None
    def start(self):self.board=Board(rng=self.rng,dealer=self.rng.randrange(2));self.phase=DISCARDING;self.ready=0;self.bump();self.schedule()
    def configure(self,p,mask,level,speed):
        if self.phase!=WAIT or p!=self.host() or mask&~3 or mask&self.human_colors() or level not in range(3) or speed not in range(3):raise ValueError('Invalid host setup')
        self.botmask=mask;self.difficulty=level;self.speed=speed;self.bump()
    def fill_start(self,p):
        if self.phase!=WAIT or p!=self.host():raise ValueError('Host only')
        self.botmask=3&~self.human_colors();self.start()
    def action(self,p,op,args):
        b=self.board
        if op==DISCARD and self.phase==DISCARDING and len(args)==2:b.discard_cards(p,*args)
        elif op==PLAY and self.phase==PEGGING and len(args)==1:b.play(p,args[0])
        elif op==GO and self.phase==PEGGING and not args:b.go(p)
        elif op==NEXT and not args and self.phase in (SHOW,ROUND,WON):
            self.ready|=1<<p
            if self.ready==self.human_mask():
                self.ready=0
                if self.phase==WON:self.start();return
                b.next()
        else:raise ValueError('Wrong phase or turn')
        self.phase=b.phase;self.bump();self.schedule()
    def advance(self):
        if self.due is not None and self.clock()>=self.due:
            p=self.actor
            if self.phase==DISCARDING:self.action(p,DISCARD,bot_discard(self.board,p,self.difficulty))
            else:op,args=bot_peg(self.board,self.difficulty);self.action(p,op,args)
    def snapshot(self,p):
        b=self.board;waiting=self.phase==WAIT;reveal=self.phase in (SHOW,ROUND,WON);s=bytearray(128)
        s[:14]=bytes([self.phase,p,NONE if waiting else b.turn,2,3,self.ready,NONE if waiting else b.winner,self.revision&255,self.revision>>8,self.human_mask(),self.botmask,self.difficulty,self.speed,self.host()])
        s[14:18]=bytes([*b.score,*b.rear]) if not waiting else bytes(4);s[18]=b.dealer;s[19]=0 if waiting else sum((1<<q) for q in range(2) if b.discard[q]);s[20:22]=struct.pack('<H',0 if waiting else b.round)
        s[22]=NONE if waiting else b.cut;s[23]=0 if waiting else b.total;s[24]=0 if waiting else b.passed;s[25]=NONE if waiting else b.last;s[26]=b.stage;s[27]=0 if waiting else len(b.history);s[28]=0 if waiting else len(b.seq)
        s[29:35]=bytes([NONE]*6 if waiting else b.hand[p])
        for q in range(2):s[35+q*4:39+q*4]=bytes(b.keep[q] if not waiting and (q==p or reveal) else [NONE]*4)
        s[43:47]=bytes(b.crib if reveal else [NONE]*4)
        s[47:49]=bytes(0 if waiting else b.played[q] if q==p or reveal else (1<<b.played[q].bit_count())-1 for q in range(2));s[49]=0 if waiting else b.discard[p]
        s[50:58]=bytes(([] if waiting else b.history)+[NONE]*(8-(0 if waiting else len(b.history))));s[58:66]=bytes(([] if waiting else b.owners)+[NONE]*(8-(0 if waiting else len(b.owners))));s[66:74]=bytes(([] if waiting else b.seq)+[NONE]*(8-(0 if waiting else len(b.seq))));s[74:78]=bytes(b.event if not waiting else [0]*4)
        if reveal and b.cut<52:
            s[78:81]=bytes(b.shown)
            for stage,h in enumerate((b.keep[b.dealer^1],b.keep[b.dealer],b.crib)):s[81+stage*5:86+stage*5]=bytes(count(h,b.cut,stage==2)[1])
        return bytes(s)

class CribbageEngine:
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
            expected={STATE:0,DISCARD:2,PLAY:1,NEXT:0,GO:0,LEAVE:0,CONFIG:3,FILL_START:0}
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
                    if op in (DISCARD,PLAY,GO,NEXT):t.action(p,op,list(request[8:8+count]))
                    elif op==CONFIG:t.configure(p,a,b,c)
                    elif op==FILL_START:t.fill_start(p)
                data=t.snapshot(chair)
        except ValueError:status=1
        frames=[bytes([VERSION,seq,slot,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,bytes(request),frames)
        return frames
