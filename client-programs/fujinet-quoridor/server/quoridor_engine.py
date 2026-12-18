"""Shared Quoridor tables, protocol 14. Rules live in quoridor_rules.py."""
import time,random,struct
from quoridor_rules import Board,mask_for,choose_bot,MOVE,WALL,PASS,NONE
VERSION=14
STATE,READY,LEAVE,CONFIG,FILL_START=1,4,5,6,7
WAIT,PLAYING,WON,LEFT=range(4)
TABLE_COUNTS=(2,2,2,2,4,4,4,4)
BOT_DELAYS=(.2,.75,2.)
class Table:
    def __init__(self,n,clock=time.monotonic,rng=None):
        self.n=n;self.clock=clock;self.rng=rng or random.SystemRandom();self.colors=[p for p in range(4) if mask_for(n)&(1<<p)];self.players=[None]*n
        self.board=Board(n);self.phase=WAIT;self.revision=0;self.botmask=0;self.difficulty=self.speed=1;self.ready=0;self.due=None;self.seed=197
        self.previous=[NONE]*4;self.moves=0;self.last=(0,[0,0,0]);self.starter=0
    def host(self):return next((self.colors[i] for i,k in enumerate(self.players) if k is not None),NONE)
    def human_mask(self):return sum(1<<i for i,k in enumerate(self.players) if k is not None)
    def human_colors(self):return sum(1<<self.colors[i] for i,k in enumerate(self.players) if k is not None)
    def bump(self):self.revision=(self.revision+1)&65535
    def schedule(self):self.due=self.clock()+BOT_DELAYS[self.speed] if self.phase==PLAYING and self.botmask&(1<<self.board.turn) else None
    def start(self):
        self.starter=self.rng.choice(self.colors);self.board=Board(self.n,self.starter);self.phase=PLAYING;self.ready=0;self.moves=0;self.previous=[NONE]*4;self.last=(0,[0,0,0]);self.bump();self.schedule()
    def configure(self,p,mask,level,speed):
        if self.phase!=WAIT or p!=self.host() or mask&~self.board.mask or mask&self.human_colors() or level not in range(3) or speed not in range(3):raise ValueError('Invalid host setup')
        self.botmask=mask;self.difficulty=level;self.speed=speed;self.bump()
    def fill_start(self,p):
        if self.phase!=WAIT or p!=self.host():raise ValueError('Host only')
        self.botmask=self.board.mask&~self.human_colors();self.start()
    def action(self,p,op,args):
        if self.phase!=PLAYING or p!=self.board.turn:raise ValueError('Not your turn')
        old=self.board.pawn[p];self.board.apply(op,args)
        if op==MOVE:self.previous[p]=old
        self.moves=(self.moves+1)&65535;self.last=(op,list(args)+[0]*(3-len(args)))
        if self.board.winner!=NONE:self.phase=WON
        self.bump();self.schedule()
    def advance(self):
        if self.due is not None and self.clock()>=self.due:
            p=self.board.turn;(op,args),self.seed=choose_bot(self.board,self.difficulty,self.seed,self.previous[p]);self.action(p,op,args)
    def snapshot(self,chair):
        b=self.board;p=self.colors[chair];s=bytearray(80)
        s[:14]=bytes([self.phase,p,b.turn,self.n,b.mask,self.ready,b.winner,self.revision&255,self.revision>>8,self.human_mask(),self.botmask,self.difficulty,self.speed,self.host()])
        s[14:38]=bytes([*b.pawn,*b.stock,*b.h,*b.v]);s[38:40]=struct.pack('<H',self.moves);s[40:44]=bytes([self.last[0],*self.last[1]]);s[44]=self.starter
        if self.phase==PLAYING and p==b.turn:
            for z in b.moves(p):s[45+z//8]|=1<<(z%8)
        return bytes(s)
class QuoridorEngine:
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
            expected={STATE:0,MOVE:1,WALL:3,READY:0,LEAVE:0,CONFIG:3,FILL_START:0,PASS:0}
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
                    if op in (MOVE,WALL,PASS):t.action(p,op,list(request[8:8+count]))
                    elif op==CONFIG:t.configure(p,a,b,c)
                    elif op==FILL_START:t.fill_start(p)
                    elif op==READY:
                        if t.phase!=WON:raise ValueError('Not finished')
                        t.ready|=1<<chair;t.bump()
                        if t.ready==t.human_mask():t.start()
                data=t.snapshot(chair)
        except ValueError:status=1
        frames=[bytes([VERSION,seq,slot,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,bytes(request),frames)
        return frames
