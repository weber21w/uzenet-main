"""Chinese checkers authority, independent of transport and graphics."""
import json
from pathlib import Path
import struct
import time
from checkers_bots import choose_move
COORDS=[tuple(p) for p in json.loads(Path(__file__).with_name('geometry.json').read_text())]
INDEX={p:i for i,p in enumerate(COORDS)}
DIRS=((1,0),(0,1),(-1,1),(-1,0),(0,-1),(1,-1))
VERSION=13
STATE,MOVE,READY,LEAVE,PASS,CONFIG,FILL_START=range(1,8)
BOT_DELAYS=(.2,.75,2.0)
WAIT,PLAYING,WON,LEFT=range(4)
TABLE_COUNTS=(2,2,3,3,4,4,6,6)
def camp(i):
    q,r=COORDS[i]
    return 1 if r>4 else 2 if q+r>4 else 3 if q>4 else 4 if r<-4 else 5 if q+r<-4 else 6 if q<-4 else 0
def target(p):return (p+2)%6+1
def mask_for(n):return {2:9,3:21,4:27,6:63}[n]
def initial(n):
    mask=mask_for(n)
    return [camp(i) if camp(i) and mask&(1<<(camp(i)-1)) else 0 for i in range(121)]
def neighbor(a,d):
    q,r=COORDS[a];dq,dr=DIRS[d];return INDEX.get((q+dq,r+dr))
def path_legal(board,p,path):
    if not 2<=len(path)<=121 or any(type(i)!=int or not 0<=i<121 for i in path):return False
    if board[path[0]]!=p or len(set(path))!=len(path):return False
    goal=camp(path[0])==target(p)
    for a,z in zip(path,path[1:]):
        if board[z] or (goal and camp(z)!=target(p)):return False
        found=False
        for d in range(6):
            mid=neighbor(a,d)
            if mid==z and len(path)==2:found=True;break
            if mid is not None and mid!=path[0] and board[mid] and neighbor(mid,d)==z:found=True;break
        if not found:return False
        goal |= camp(z)==target(p)
    return True
def legal_paths(board,p):
    for src in range(121):
        if board[src]!=p:continue
        for d in range(6):
            z=neighbor(src,d)
            if z is not None and path_legal(board,p,[src,z]):yield [src,z]
        todo=[[src]];seen={src}
        while todo:
            path=todo.pop()
            for d in range(6):
                mid=neighbor(path[-1],d);z=neighbor(mid,d) if mid is not None else None
                if z is not None and z not in seen and path_legal(board,p,path+[z]):
                    seen.add(z);nxt=path+[z];yield nxt;todo.append(nxt)
def won(board,p):return sum(v==p for v in board)==10 and all(v!=p or camp(i)==target(p) for i,v in enumerate(board))
class Table:
    def __init__(self,n,clock=time.monotonic):
        self.n=n;self.players=[None]*n;self.colors=[p for p in range(1,7) if mask_for(n)&(1<<(p-1))]
        self.phase=WAIT;self.board=initial(n);self.turn=self.colors[0];self.revision=0;self.winner=0;self.ready=0
        self.last=[255,255];self.moves=0
        self.clock=clock;self.botmask=0;self.difficulty=1;self.speed=1;self.due=None;self.seed=197;self.botlast={p:(255,255) for p in self.colors}
    def host(self):return next((self.colors[i] for i,k in enumerate(self.players) if k is not None),0)
    def human_mask(self):return sum(1<<i for i,k in enumerate(self.players) if k is not None)
    def human_colors(self):return sum(1<<(self.colors[i]-1) for i,k in enumerate(self.players) if k is not None)
    def schedule(self):self.due=self.clock()+BOT_DELAYS[self.speed] if self.phase==PLAYING and self.botmask&(1<<(self.turn-1)) else None
    def configure(self,p,mask,level,speed):
        if self.phase!=WAIT or p!=self.host() or mask&~mask_for(self.n) or mask&self.human_colors() or level>2 or speed>2:raise ValueError('Invalid host setup')
        self.botmask=mask;self.difficulty=level;self.speed=speed;self.bump()
    def fill_start(self,p):
        if self.phase!=WAIT or p!=self.host():raise ValueError('Host only')
        self.botmask=mask_for(self.n)&~self.human_colors();self.start()
    def advance(self):
        if self.due is None or self.clock()<self.due:return
        p=self.turn;path,self.seed=choose_move(self.board,p,self.difficulty,self.seed,self.botlast[p])
        if path:
            self.botlast[p]=(path[0],path[-1]);self.move(p,path)
        else:
            self.turn=self.colors[(self.colors.index(p)+1)%self.n];self.bump();self.schedule()
    def bump(self):self.revision=(self.revision+1)&65535
    def start(self):
        self.board=initial(self.n);self.phase=PLAYING;self.turn=self.colors[0];self.winner=self.ready=self.moves=0;self.last=[255,255];self.botlast={p:(255,255) for p in self.colors};self.bump();self.schedule()
    def move(self,p,path):
        if self.phase!=PLAYING or p!=self.turn or not path_legal(self.board,p,path):raise ValueError('Illegal move')
        self.board[path[0]]=0;self.board[path[-1]]=p;self.last=[path[0],path[-1]];self.moves=(self.moves+1)&65535
        if won(self.board,p):self.winner=p;self.phase=WON
        else:self.turn=self.colors[(self.colors.index(p)+1)%self.n]
        self.bump();self.schedule()
    def snapshot(self,chair):
        s=bytearray(144)
        s[:12]=bytes([self.phase,self.colors[chair],self.turn,self.n,mask_for(self.n),self.ready,self.winner,self.revision&255,self.revision>>8,
                      sum(1<<i for i,p in enumerate(self.players) if p is not None),*self.last])
        s[12:133]=bytes(self.board);s[133:135]=struct.pack('<H',self.moves)
        s[135:139]=bytes([self.botmask,self.difficulty,self.speed,self.host()])
        return bytes(s)
class CheckersEngine:
    def __init__(self,clock=time.monotonic):self.clock=clock;self.tables=[Table(n,clock) for n in TABLE_COUNTS];self.clients={};self.seen={}
    def remove(self,key):
        self.seen.pop(key,None)
        for i,t in enumerate(self.tables):
            if key not in t.players:continue
            t.players[t.players.index(key)]=None;t.ready=0
            if not any(p is not None for p in t.players):self.tables[i]=Table(t.n,self.clock)
            else:
                if t.phase!=WAIT:t.phase=LEFT
                t.due=None;t.bump()
    def advance(self):
        for t in self.tables:t.advance()
    def handle(self,uid,request):
        if len(request)!=130 or request[0]!=VERSION or request[2]>3:return []
        _,seq,slot,op,number,lo,hi,count=request[:8];key=(uid,slot);now=self.clock()
        for k,v in list(self.seen.items()):
            if now-v>=180:self.remove(k)
        self.clients={k:v for k,v in self.clients.items() if now-v[0]<180};prior=self.clients.get(key)
        if prior and prior[1]==request:
            if key in self.seen:self.seen[key]=now
            return prior[2]
        self.advance()
        data=b'';status=0
        try:
            if number>=8 or op not in range(1,8) or count>121 or any(request[8+count:]):raise ValueError('Bad packet')
            if (op==MOVE and count<2) or (op==CONFIG and count!=3) or (op not in (MOVE,CONFIG) and count):raise ValueError('Bad count')
            if prior and now-prior[0]<.2:raise ValueError('Rate limit')
            if key not in self.clients and len(self.clients)>=128:raise ValueError('Capacity')
            current=next((i for i,t in enumerate(self.tables) if key in t.players),number)
            if current!=number:raise ValueError('Leave first')
            t=self.tables[number]
            if op==LEAVE:self.remove(key)
            else:
                if key not in t.players:
                    available=[i for i,k in enumerate(t.players) if k is None and not t.botmask&(1<<(t.colors[i]-1))]
                    if op!=STATE or t.phase!=WAIT or not available:raise ValueError('Unavailable')
                    t.players[available[0]]=key;t.bump()
                    if all(p is not None for p in t.players):t.start()
                chair=t.players.index(key);p=t.colors[chair];self.seen[key]=now
                if op!=STATE:
                    if lo+(hi<<8)!=t.revision:raise ValueError('Stale revision')
                    if op==MOVE:t.move(p,list(request[8:8+count]))
                    elif op==CONFIG:t.configure(p,*request[8:11])
                    elif op==FILL_START:t.fill_start(p)
                    elif op==PASS:
                        if t.phase!=PLAYING or p!=t.turn or next(legal_paths(t.board,p),None) is not None:raise ValueError('Cannot pass')
                        t.turn=t.colors[(chair+1)%t.n];t.bump();t.schedule()
                    elif op==READY:
                        if t.phase!=WON:raise ValueError('Not finished')
                        t.ready|=1<<chair;t.bump()
                        if t.ready==t.human_mask():t.start()
                data=t.snapshot(chair)
        except ValueError:status=1
        frames=[bytes([VERSION,seq,slot,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,bytes(request),frames)
        return frames
