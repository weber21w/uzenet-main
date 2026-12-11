"""Bounded UzeNet tables for Reversi."""
import struct
import time

class Table:
    def __init__(self):
        self.players=[None,None]
        self.board=[0]*64
        self.turn=1
        self.phase=self.result=self.revision=self.ready=self.passed=0

    def start(self):
        self.board=[0]*64
        self.board[27]=self.board[36]=2
        self.board[28]=self.board[35]=1
        self.turn=1
        self.phase,self.result,self.ready,self.passed=1,0,0,0
        self.revision=(self.revision+1)%256

    def flips(self,player,square):
        if not 0<=square<64 or self.board[square]:return []
        x,y=square%8,square//8
        result=[]
        for dx,dy in ((-1,-1),(0,-1),(1,-1),(-1,0),(1,0),(-1,1),(0,1),(1,1)):
            line=[];cx,cy=x+dx,y+dy
            while 0<=cx<8 and 0<=cy<8 and self.board[cy*8+cx]==3-player:
                line.append(cy*8+cx);cx+=dx;cy+=dy
            if line and 0<=cx<8 and 0<=cy<8 and self.board[cy*8+cx]==player:result.extend(line)
        return result

    def legal(self,player):
        return [i for i in range(64) if self.flips(player,i)]

    def drop(self,player,square,revision):
        if self.phase!=1 or player!=self.turn or revision!=self.revision:raise ValueError('Turn changed')
        flips=self.flips(player,square)
        if not flips:raise ValueError('Illegal move')
        for i in flips+[square]:self.board[i]=player
        self.revision=(self.revision+1)%256;self.passed=0
        other=3-player
        if self.legal(other):self.turn=other
        elif self.legal(player):self.turn=player;self.passed=other
        else:
            self.phase=2
            black,white=self.board.count(1),self.board.count(2)
            self.result=1 if black>white else 2 if white>black else 3

class ReversiAdapter:
    def __init__(self, clock=time.monotonic):
        self.clock=clock
        self.tables=[Table() for _ in range(16)]
        self.clients={}
        self.seen={}

    def remove(self,key):
        self.seen.pop(key,None)
        for n,table in enumerate(self.tables):
            if key not in table.players:continue
            i=table.players.index(key);table.players[i]=None
            table.ready=0;table.revision=(table.revision+1)%256
            if not any(table.players):self.tables[n]=Table()
            elif table.phase!=0:table.phase,table.result=2,4

    def handle(self,uid,request):
        if len(request)!=7 or request[0]!=7 or request[2]>3:return []
        _,seq,seat,op,number,arg,revision=request
        now=self.clock();key=(uid,seat)
        for old,seen in list(self.seen.items()):
            if now-seen>60:self.remove(old)
        self.clients={k:v for k,v in self.clients.items() if now-v[0]<60}
        prior=self.clients.get(key)
        if prior and prior[1]==request:return prior[2]
        status,data=0,b''
        try:
            if number>=16 or op not in (1,2,3,5):raise ValueError('Invalid operation')
            if prior and now-prior[0]<.2:raise ValueError('Rate limit')
            if key not in self.clients and len(self.clients)>=128:raise ValueError('Capacity')
            table=self.tables[number]
            current=next((i for i,t in enumerate(self.tables) if key in t.players),None)
            if current is not None and current!=number:raise ValueError('Leave first')
            if op==5:self.remove(key)
            else:
                if key not in table.players:
                    if op!=1 or table.phase!=0 or None not in table.players:raise ValueError('Table unavailable')
                    table.players[table.players.index(None)]=key
                    if all(table.players):table.start()
                player=table.players.index(key)+1
                self.seen[key]=now
                if op==2:table.drop(player,arg,revision)
                elif op==3:
                    if table.phase!=2 or table.result==4 or revision!=table.revision:raise ValueError('Rematch unavailable')
                    table.ready |= 1<<(player-1)
                    if table.ready==3:table.start()
                hints=[0]*8
                if table.phase==1 and player==table.turn:
                    for square in table.legal(player):hints[square//8]|=1<<(square%8)
                data=bytes([table.phase,player,table.turn,table.result,table.revision,table.ready,
                            sum(1<<i for i,p in enumerate(table.players) if p),table.passed]+table.board+hints+[table.board.count(1),table.board.count(2)])
        except ValueError:status=1
        frame=bytes([7,seq,seat,status])+struct.pack('<HH',0,len(data))+data
        frames=[frame]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,request,frames)
        return frames
