"""Local relay and scripted Atari wire client for compatibility tests."""
import select,socket,threading,time
from test_reversi import reference

class Relay:
    def __init__(self):
        self.listener=socket.socket();self.listener.bind(('127.0.0.1',0));self.listener.listen();self.listener.settimeout(.2)
        self.port=self.listener.getsockname()[1];self.stop=threading.Event();self.sockets=[]
        self.thread=threading.Thread(target=self.run,daemon=True);self.thread.start()
    def run(self):
        try:
            while len(self.sockets)<2 and not self.stop.is_set():
                try:s,_=self.listener.accept();self.sockets.append(s)
                except socket.timeout:continue
            if len(self.sockets)!=2:return
            for i,s in enumerate(self.sockets):s.sendall(bytes([i]))
            while not self.stop.is_set():
                ready,_,_=select.select(self.sockets,[],[],.1)
                for s in ready:
                    data=s.recv(4096)
                    if not data:return
                    other=self.sockets[1-self.sockets.index(s)]
                    # Exercise stream fragmentation rather than packet boundaries.
                    other.sendall(data[:1])
                    if len(data)>1:other.sendall(data[1:])
        except OSError:pass
        finally:
            for s in self.sockets:s.close()
    def close(self):
        self.stop.set();self.thread.join(timeout=2);self.listener.close()

class Atari:
    def __init__(self,port):
        self.socket=socket.create_connection(('127.0.0.1',port));self.socket.settimeout(.2)
        self.stop=threading.Event();self.again=threading.Event();self.done=threading.Event();self.errors=[];self.records=[];self.passes=0
        self.thread=threading.Thread(target=self.run,daemon=True);self.thread.start()
    def read(self,count=1):
        while not self.stop.is_set():
            try:
                data=self.socket.recv(count)
                if not data:raise EOFError()
                return data
            except socket.timeout:continue
        raise EOFError()
    def line(self):
        b=bytearray()
        while True:
            c=self.read()
            if c==b'\x9b':return bytes(b)
            b.extend(c)
    def send(self,square,trigger):
        b=f'{22+5*(square%8)},{5+4*(square//8)},{trigger}'.encode()+b'\x9b'
        self.socket.sendall(b)
    def run(self):
        try:
            role=self.read()[0];self.player=1 if role else 2
            self.socket.sendall(b'ATTEST\x9b');self.line()
            while not self.stop.is_set():
                self.board=[0]*64;self.board[27]=self.board[36]=1;self.board[28]=self.board[35]=2;turn=1
                while True:
                    legal=reference(self.board,turn)
                    if not legal and not reference(self.board,3-turn):break
                    if turn==self.player:
                        if not legal:self.send(0,2);self.passes+=1;turn=3-turn;continue
                        square=min(legal);self.send(square,1);self.send(square,0)
                    else:
                        record=self.line();self.records.append(record);x,y,trigger=map(int,record.split(b','))
                        if trigger==5:return
                        if trigger in (1,3,4):continue
                        if trigger==2:
                            assert not legal;self.passes+=1;turn=3-turn;continue
                        assert trigger==0 and (x-22)%5==0 and (y-5)%4==0
                        square=((y-5)//4)*8+(x-22)//5
                    assert square in legal,(turn,square)
                    for i in legal[square]|{square}:self.board[i]=turn
                    turn=3-turn
                self.done.set()
                while not self.stop.is_set() and not self.again.wait(.1):pass
                self.again.clear();self.done.clear()
        except (EOFError,OSError):pass
        except Exception as exc:self.errors.append(repr(exc));self.done.set()
    def close(self):
        self.stop.set();self.thread.join(timeout=2);self.socket.close()
