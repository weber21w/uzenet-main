"""Translate the lobby Atari Reversi TCP protocol into Room state snapshots."""
from player_names import player_name
import errno
import socket
import struct
import time
from reversi_adapter import ReversiAdapter,Table

class Peer:
    def __init__(self,address,name,now):
        self.socket=socket.socket(socket.AF_INET,socket.SOCK_STREAM)
        self.socket.setblocking(False)
        error=self.socket.connect_ex(address)
        if error not in (0,errno.EINPROGRESS,errno.EWOULDBLOCK,errno.EALREADY,10035):
            self.socket.close();raise OSError(error,'Connect failed')
        self.connected=error==0;self.created=now;self.seen=now
        self.name=name;self.player=1;self.stage=0;self.input=bytearray();self.output=bytearray()
        self.table=Table();self.closed=False

    def close(self):
        if not self.closed:self.socket.close();self.closed=True

    def failed(self):
        self.close();self.table.phase=2;self.table.result=4

    def start(self):
        self.table.start()
        self.table.board[27]=self.table.board[36]=1
        self.table.board[28]=self.table.board[35]=2

    def record(self,square,trigger):
        self.output.extend(f'{22+5*(square%8)},{5+4*(square//8)},{trigger}'.encode()+b'\x9b')
        if len(self.output)>2048:raise ValueError('Output overflow')

    def finish_or_pass(self):
        t=self.table
        if all(t.board) or (not t.legal(1) and not t.legal(2)):
            t.phase=2
            a,b=t.board.count(1),t.board.count(2)
            t.result=1 if a>b else 2 if b>a else 3
        elif t.turn==self.player and not t.legal(self.player):
            self.record(0,2);t.passed=self.player;t.turn=3-self.player
            t.revision=(t.revision+1)%256

    def move(self,player,square):
        t=self.table
        if t.phase!=1 or t.turn!=player:raise ValueError('Wrong turn')
        flips=t.flips(player,square)
        if not flips:return False  # The Atari also transmits rejected attempts.
        for i in flips+[square]:t.board[i]=player
        t.turn=3-player;t.passed=0;t.revision=(t.revision+1)%256
        self.finish_or_pass();return True

    def pump(self,now):
        if self.closed:return
        try:
            if not self.connected:
                import select
                _,ready,errors=select.select([], [self.socket], [self.socket],0)
                if errors:raise OSError('Connect failed')
                if not ready:
                    if now-self.created>10:raise OSError('Connect timeout')
                    return
                if self.socket.getsockopt(socket.SOL_SOCKET,socket.SO_ERROR):raise OSError('Connect failed')
                self.connected=True
            if self.stage<2 and now-self.created>120:raise OSError('Handshake timeout')
            for _ in range(4):
                try:data=self.socket.recv(1024)
                except BlockingIOError:break
                if not data:raise EOFError()
                self.input.extend(data)
                if len(self.input)>4096:raise ValueError('Input overflow')
            if self.stage==0 and self.input:
                role=self.input.pop(0)
                if role not in (0,1):raise ValueError('Invalid player assignment')
                self.player=1 if role else 2;self.stage=1
                self.output.extend(self.name.encode('ascii')[:8]+b'\x9b')
            while b'\x9b' in self.input:
                if self.stage==2 and self.table.phase==2:break
                end=self.input.index(0x9b)
                if end>64:raise ValueError('Long record')
                line=bytes(self.input[:end]);del self.input[:end+1]
                if self.stage==1:
                    if not 1<=len(line)<=8:raise ValueError('Invalid name')
                    self.stage=2;self.start();continue
                parts=line.split(b',')
                if len(parts)!=3:raise ValueError('Invalid move record')
                x,y,trigger=(int(p) for p in parts)
                if trigger in (1,3,4):continue
                if trigger==5:self.failed();return
                t=self.table;other=3-self.player
                if t.turn!=other:raise ValueError('Out-of-turn peer')
                if trigger==2:
                    if t.legal(other):continue
                    t.turn=self.player;t.passed=other;t.revision=(t.revision+1)%256
                    self.finish_or_pass();continue
                if trigger!=0 or not (22<=x<=57 and 5<=y<=33) or (x-22)%5 or (y-5)%4:raise ValueError('Invalid coordinates')
                self.move(other,((y-5)//4)*8+(x-22)//5)
            if len(self.input)>64 and b'\x9b' not in self.input:raise ValueError('Unterminated record')
            if self.output:
                try:n=self.socket.send(self.output);del self.output[:n]
                except BlockingIOError:pass
        except (OSError,EOFError,ValueError):self.failed()

    def state(self):
        t=self.table;hints=[0]*8
        if t.phase==1 and t.turn==self.player:
            for square in t.legal(self.player):hints[square//8]|=1<<(square%8)
        occupied=3 if self.stage==2 else 1<<(self.player-1)
        return bytes([t.phase,self.player,t.turn,t.result,t.revision,0,occupied,t.passed]+t.board+hints+[t.board.count(1),t.board.count(2)])

class ReversiGateway:
    def __init__(self,host,port,clock=time.monotonic):
        # Only the administrator configures this destination, never a ROM request.
        self.address=(socket.gethostbyname(host),port)
        self.local=ReversiAdapter(clock);self.clock=clock;self.peers={};self.cache={}

    def close(self):
        for p in self.peers.values():p.close()
        self.peers.clear()

    def handle(self,uid,request):
        now=self.clock()
        for key,p in list(self.peers.items()):
            if now-p.seen>60:p.close();del self.peers[key];self.cache.pop(key,None)
            else:p.pump(now)
        if len(request)!=7 or request[0]!=7 or request[2]>3:return []
        _,seq,seat,op,table,arg,revision=request;key=(uid,seat)
        if table!=16:
            if key in self.peers:return [bytes([7,seq,seat,1,0,0,0,0])]
            return self.local.handle(uid,request)
        old=self.cache.get(key)
        if old and old[1]==request:return old[2]
        status,data=0,b''
        try:
            if op not in (1,2,3,5):raise ValueError('Invalid command')
            if old and now-old[0]<.2:raise ValueError('Rate limit')
            if any(key in t.players for t in self.local.tables):raise ValueError('Leave local table first')
            if op==5:
                p=self.peers.pop(key,None)
                if p:
                    if p.stage==2 and not p.closed:
                        p.record(0,5);p.pump(now)
                    p.close()
            else:
                if key not in self.peers:
                    if op!=1 or len(self.peers)>=2:raise ValueError('Remote table full')
                    self.peers[key]=Peer(self.address,player_name(uid, seat),now)
                p=self.peers[key];p.seen=now;p.pump(now)
                if op==2:
                    if p.closed or p.table.revision!=revision or p.table.turn!=p.player or not p.table.flips(p.player,arg):raise ValueError('Stale or illegal move')
                    p.record(arg,0)
                    if not p.move(p.player,arg):raise ValueError('Illegal move')
                elif op==3:
                    if p.closed or p.table.phase!=2 or p.table.result==4 or p.table.revision!=revision:raise ValueError('Cannot restart')
                    p.start()
                p.pump(now);data=p.state()
        except (OSError,ValueError):status=1
        frames=[bytes([7,seq,seat,status])+struct.pack('<HH',0,len(data))+data]
        self.cache={k:v for k,v in self.cache.items() if now-v[0]<60}
        if key in self.cache or len(self.cache)<128:self.cache[key]=(now,request,frames)
        return frames
