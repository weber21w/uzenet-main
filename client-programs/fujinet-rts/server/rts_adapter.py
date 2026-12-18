"""UzeNet F8 protocol 21 to persistent RTS TCP profile 5; no simulation here."""
import socket,struct,time
class Peer:
    def __init__(self,port,table):
        self.socket=socket.create_connection(('127.0.0.1',port),2);self.socket.setblocking(False);self.input=bytearray();self.output=bytearray(struct.pack('<HBB',3,1,0)+bytes([5,table,1]));self.welcome=None;self.maps={};self.state=None;self.seen=time.monotonic();self.last_mutation=None
    def close(self):self.socket.close()
    def send(self,kind,seq=0,data=b''):self.output+=struct.pack('<HBB',len(data),kind,seq)+data
    def pump(self):
        if self.output:
            try:n=self.socket.send(self.output);del self.output[:n]
            except BlockingIOError:pass
        for _ in range(8):
            try:data=self.socket.recv(2048)
            except BlockingIOError:break
            if not data:raise EOFError('RTS closed')
            self.input+=data
            if len(self.input)>4096:raise ValueError('RTS input bound')
        while len(self.input)>=4:
            n,kind,seq=struct.unpack('<HBB',self.input[:4])
            if n>176:raise ValueError('RTS frame bound')
            if len(self.input)<n+4:break
            payload=bytes(self.input[4:4+n]);del self.input[:4+n]
            if kind==2 and n==10:self.welcome=payload
            elif kind==3 and n==70 and payload[0]<16:self.maps[payload[0]]=payload
            elif kind==4 and n==176:self.state=payload
            else:raise ValueError('RTS reply')
        if len(self.output)>128:raise ValueError('RTS output bound')
    def pop(self):
        if self.welcome is not None:p=self.welcome;self.welcome=None;return 2,p
        if self.maps:i=min(self.maps);return 3,self.maps.pop(i)
        if self.state is not None:p=self.state;self.state=None;return 4,p
        return 0,b''
class RtsAdapter:
    def __init__(self,port=8105,clock=time.monotonic):
        if not 1<=port<=65535:raise ValueError('Invalid server port')
        self.port=port;self.clock=clock;self.peers={}
    def close(self):
        for p in self.peers.values():p.close()
        self.peers.clear()
    def handle(self,uid,request):
        if len(request)!=12 or request[0]!=21 or request[2]>3:return []
        _,seq,slot,op,table,lo,hi,unit,a,b,reserved,pad=request;key=(uid,slot);status=0;kind=0;data=b'';now=self.clock()
        for k,p in list(self.peers.items()):
            if now-p.seen>45:p.close();del self.peers[k]
        try:
            if table>3 or op not in range(1,20) or reserved or pad:raise ValueError('Bad packet')
            if op==9:
                p=self.peers.pop(key,None)
                if p:
                    try:p.send(8);p.pump()
                    except (OSError,EOFError,ValueError):pass
                    finally:p.close()
                kind=8
            else:
                if key not in self.peers:
                    if op!=1 or len(self.peers)>=16:raise ValueError('Join first')
                    self.peers[key]=Peer(self.port,table);self.peers[key].table=table
                p=self.peers[key];p.seen=now
                if p.table!=table:raise ValueError('Leave first')
                if op in (1,10):
                    if lo or hi or unit or a or b:raise ValueError('Unused arguments')
                    p.send(7 if op==10 else 6)
                elif op==11:
                    if lo or hi or a>96 or b>96 or a&7 or b&7:raise ValueError('View bounds')
                    # Drop already buffered maps. Late old frames retain their token.
                    p.maps.clear();p.send(10,seq,bytes([a,b,unit]))
                else:
                    wire=bytes([lo,hi,op-4 if op>=12 else op-1,unit,a,b])
                    if op in (7,8) and (unit or a or b):raise ValueError('Unused arguments')
                    if p.last_mutation!=(seq,wire):p.send(5,seq,wire);p.last_mutation=(seq,wire)
                p.pump();kind,data=p.pop()
        except (OSError,EOFError,ValueError):
            status=1
            p=self.peers.pop(key,None)
            if p:p.close()
        return [bytes([21,seq,slot,status,kind,0,len(data),0])+data]
