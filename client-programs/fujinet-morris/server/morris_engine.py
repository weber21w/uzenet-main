"""Shared public-board Morris tables, protocol 20."""
import time,struct
from morris_rules import Board,choose_bot,PLACE,MOVE,TAKE,NONE
VERSION=20
STATE,READY,LEAVE,CONFIG,FILL_START=1,8,5,6,7
WAIT,PLAYING,WON,LEFT=0,1,2,3
TABLE_COUNTS=(2,)*8
BOT_DELAYS=(.2,.75,2.)
class Table:
    def __init__(self,n=2,clock=time.monotonic):
        self.n=2;self.clock=clock;self.players=[None,None];self.board=Board();self.phase=WAIT;self.revision=0;self.botmask=0;self.difficulty=self.speed=1;self.ready=0;self.due=None;self.seed=197;self.starter=0
    def host(self):return next((i for i,k in enumerate(self.players) if k is not None),NONE)
    def human_mask(self):return sum(1<<i for i,k in enumerate(self.players) if k is not None)
    def bump(self):self.revision=(self.revision+1)&65535
    def schedule(self):self.due=self.clock()+BOT_DELAYS[self.speed] if self.phase==PLAYING and self.botmask&(1<<self.board.turn) else None
    def start(self):
        self.board=Board();self.board.turn=self.starter;self.board.record();self.phase=PLAYING;self.ready=0;self.bump();self.schedule()
    def configure(self,p,mask,level,speed):
        if self.phase!=WAIT or p!=self.host() or mask&~3 or mask&self.human_mask() or level not in range(3) or speed not in range(3):raise ValueError('Invalid host setup')
        self.botmask=mask;self.difficulty=level;self.speed=speed;self.bump()
    def fill_start(self,p):
        if self.phase!=WAIT or p!=self.host():raise ValueError('Host only')
        self.botmask=3&~self.human_mask();self.start()
    def action(self,p,op,args):
        if self.phase!=PLAYING or p!=self.board.turn:raise ValueError('Not your turn')
        if op in (PLACE,TAKE) and len(args)==1:self.board.action(op,args[0])
        elif op==MOVE and len(args)==2:self.board.action(op,*args)
        else:raise ValueError('Bad action')
        self.phase=self.board.phase;self.bump();self.schedule()
    def advance(self):
        if self.due is not None and self.clock()>=self.due:
            args,self.seed=choose_bot(self.board,self.difficulty,self.seed)
            if args is None:raise RuntimeError('Playing table without a legal action')
            self.action(self.board.turn,args[0],list(args[1:3] if args[0]==MOVE else args[1:2]))
    def snapshot(self,p):
        b=self.board;s=bytearray(64)
        s[:14]=bytes([self.phase,p,b.turn,2,3,self.ready,b.winner,self.revision&255,self.revision>>8,self.human_mask(),self.botmask,self.difficulty,self.speed,self.host()])
        s[14:38]=bytes(b.board);s[38:42]=bytes([*b.reserve,b.capture,b.quiet]);s[42:44]=struct.pack('<H',b.moves);s[44:48]=bytes([b.frm,b.to,b.taken,int(b.flying(0))|(int(b.flying(1))<<1)])
        s[48]=self.starter
        return bytes(s)
class MorrisEngine:
    def __init__(self,clock=time.monotonic):self.clock=clock;self.tables=[Table(n,clock) for n in TABLE_COUNTS];self.clients={};self.seen={};self.bot_cursor=0
    def remove(self,key):
        self.seen.pop(key,None)
        for i,t in enumerate(self.tables):
            if key not in t.players:continue
            t.players[t.players.index(key)]=None;t.ready=0;t.due=None
            if not any(p is not None for p in t.players):self.tables[i]=Table(t.n,self.clock)
            else:
                if t.phase!=WAIT:t.phase=LEFT
                t.bump()
    def advance(self):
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
            expected={STATE:0,PLACE:1,MOVE:2,TAKE:1,READY:0,LEAVE:0,CONFIG:3,FILL_START:0}
            if number>=8 or op not in expected or count!=expected[op] or pad or any(request[8+count:11]):raise ValueError('Bad packet')
            if prior and now-prior[0]<.2:raise ValueError('Rate limit')
            if key not in self.clients and len(self.clients)>=128:raise ValueError('Capacity')
            current=next((i for i,t in enumerate(self.tables) if key in t.players),number)
            if current!=number:raise ValueError('Leave first')
            t=self.tables[number]
            if op==LEAVE:self.remove(key)
            else:
                if key not in t.players:
                    available=[i for i,k in enumerate(t.players) if k is None and not t.botmask&(1<<i)]
                    if op!=STATE or t.phase!=WAIT or not available:raise ValueError('Unavailable')
                    t.players[available[0]]=key;t.bump()
                    if all(p is not None for p in t.players):t.start()
                p=t.players.index(key);self.seen[key]=now
                if op!=STATE:
                    if lo+(hi<<8)!=t.revision:raise ValueError('Stale revision')
                    if op in (PLACE,MOVE,TAKE):t.action(p,op,list(request[8:8+count]))
                    elif op==CONFIG:t.configure(p,a,b,c)
                    elif op==FILL_START:t.fill_start(p)
                    elif op==READY:
                        if t.phase!=WON:raise ValueError('Not finished')
                        t.ready|=1<<p;t.bump()
                        if t.ready==t.human_mask():t.starter^=1;t.start()
                data=t.snapshot(p)
        except ValueError:status=1
        frames=[bytes([VERSION,seq,slot,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,bytes(request),frames)
        return frames
