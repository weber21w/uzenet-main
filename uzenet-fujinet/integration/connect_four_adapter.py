"""Bounded UzeNet tables for FujiNet's eight-column Connect Four variant."""
import struct
import time

class Table:
    def __init__(self):
        self.players = [None, None]
        self.board = [0]*56
        self.turn = 1
        self.phase = self.result = self.revision = self.ready = 0

    def start(self):
        self.board = [0]*56
        self.turn = 1
        self.phase, self.result, self.ready = 1, 0, 0
        self.revision = (self.revision+1)%256

    def drop(self, player, column, revision):
        if self.phase != 1 or player != self.turn or revision != self.revision or column >= 8:
            raise ValueError('Turn changed')
        row = next((y for y in range(6,-1,-1) if not self.board[y*8+column]), None)
        if row is None: raise ValueError('Column full')
        self.board[row*8+column] = player
        self.revision = (self.revision+1)%256
        for dx,dy in ((1,0),(0,1),(1,1),(1,-1)):
            count=1
            for sign in (-1,1):
                x,y=column+sign*dx,row+sign*dy
                while 0<=x<8 and 0<=y<7 and self.board[y*8+x]==player:
                    count+=1;x+=sign*dx;y+=sign*dy
            if count>=4:
                self.phase,self.result=2,player
                return
        if all(self.board):self.phase,self.result=2,3
        else:self.turn=3-player

class ConnectFourAdapter:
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
        if len(request)!=7 or request[0]!=6 or request[2]>3:return []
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
                data=bytes([table.phase,player,table.turn,table.result,table.revision,table.ready,
                            sum(1<<i for i,p in enumerate(table.players) if p),0]+table.board)
        except ValueError:status=1
        frame=bytes([6,seq,seat,status])+struct.pack('<HH',0,len(data))+data
        frames=[frame]
        if key in self.clients or len(self.clients)<128:self.clients[key]=(now,request,frames)
        return frames
