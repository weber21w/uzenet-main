"""Authoritative bounded RTS TCP service. Standard library, no HTTP polling."""
import argparse,asyncio,collections,contextlib,struct,time
from pathlib import Path
PROFILE=5;MAX_FRAME=176;HELLO,WELCOME,MAP,STATE,ORDER,POLL,RESYNC,BYE,ERROR,VIEW=range(1,11)
ROOT=Path(__file__).resolve().parents[1]
def frame(kind,seq=0,data=b''):
    if len(data)>MAX_FRAME:raise ValueError('Frame too large')
    return struct.pack('<HBB',len(data),kind,seq)+data
class Core:
    def __init__(self,worker):self.worker=worker;self.p=None;self.snapshot=bytes(176);self.world=bytes(16384)
    async def rpc(self,op,*args):
        if self.p is None:self.p=await asyncio.create_subprocess_exec(str(self.worker),stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE,stderr=asyncio.subprocess.DEVNULL)
        data=bytes([op,*args]);self.p.stdin.write(data+bytes(12-len(data)));await self.p.stdin.drain()
        reply=await asyncio.wait_for(self.p.stdout.readexactly(16561),2);self.snapshot=reply[1:177];self.world=reply[177:];return bool(reply[0])
    async def close(self):
        if self.p and self.p.returncode is None:
            self.p.stdin.close()
            with contextlib.suppress(asyncio.TimeoutError):await asyncio.wait_for(self.p.wait(),2)
            if self.p.returncode is None:self.p.kill();await self.p.wait()
class Peer:
    def __init__(self,reader,writer):
        self.reader=reader;self.writer=writer;self.table=None;self.team=0;self.seen=time.monotonic();self.last_order=0.;self.ack=0;self.status=0;self.cache=collections.deque(maxlen=1);self.view=(0,0,0);self.map_seen=[None]*16;self.welcome=None;self.maps={};self.state=None;self.event=asyncio.Event();self.closed=False;self.sender=None
    def publish(self,s,w,full=False):
        for i in range(16):
            x,y,token=self.view;row=y+i*2
            block=w[row*128+x:row*128+x+32]+w[(row+1)*128+x:(row+1)*128+x+32]
            if full or self.map_seen[i]!=block:self.maps[i]=bytes([i])+s[4:6]+bytes(self.view)+block;self.map_seen[i]=block
        data=bytearray(s);data[2]=self.team;data[8]=self.ack;data[9]=self.status;data[172]=(data[172]&3)|(self.table.ready<<4);self.state=bytes(data);self.event.set()
    async def send_loop(self):
        try:
            while not self.closed:
                await self.event.wait();self.event.clear();out=bytearray()
                if self.welcome is not None:out+=frame(WELCOME,0,self.welcome);self.welcome=None
                for i in sorted(self.maps):out+=frame(MAP,0,self.maps[i])
                self.maps.clear()
                if self.state is not None:out+=frame(STATE,0,self.state);self.state=None
                if len(out)>1400:raise ValueError('Output bound')
                self.writer.write(out);await asyncio.wait_for(self.writer.drain(),2)
        except (OSError,ValueError,asyncio.TimeoutError):self.writer.close()
class Table:
    def __init__(self,service):self.service=service;self.core=Core(service.worker);self.players=[None,None];self.bots=0;self.epoch=1;self.ready=0;self.lock=asyncio.Lock();self.due=time.monotonic()+.5
    def humans(self):return sum(1<<i for i,p in enumerate(self.players) if p is not None)
    async def init(self):await self.core.rpc(0,self.epoch&255,self.epoch>>8);await self.core.rpc(1,self.humans(),self.bots)
    def publish(self,full=False):
        for p in self.players:
            if p:p.publish(self.core.snapshot,self.core.world,full)
    async def join(self,p):
        async with self.lock:
            if self.core.p is None:await self.init()
            seats=[i for i,x in enumerate(self.players) if x is None and not self.bots&(1<<i)]
            if self.core.snapshot[1]!=0 or not seats:raise ValueError('Table unavailable')
            p.team=seats[0];p.table=self;self.players[p.team]=p;await self.core.rpc(1,self.humans(),self.bots)
            if self.humans()==3:await self.core.rpc(2);self.due=time.monotonic()+.5
            p.welcome=bytes([PROFILE,p.team,128,128,16,14,64,0,self.epoch&255,self.epoch>>8]);self.publish()
    async def order(self,p,seq,data):
        if len(data)!=6:return
        async with self.lock:
            epoch,op,unit,a,b=struct.unpack('<HBBBB',data);prior=next((v for v in p.cache if v[0]==seq and v[1]==epoch),None)
            if prior:p.ack=seq;p.status=prior[3] if prior[2]==data else 1;return
            now=time.monotonic();ok=False
            if epoch==self.epoch and now-p.last_order>=.2:
                p.last_order=now
                if 1<=op<=5 or 8<=op<=15:ok=await self.core.rpc(3,p.team,op,unit,a,b)
                elif op==7 and not (unit or a or b) and self.core.snapshot[1]==0 and self.players.index(p)==next(i for i,x in enumerate(self.players) if x):
                    self.bots=3&~self.humans();await self.core.rpc(1,self.humans(),self.bots);ok=await self.core.rpc(2);self.due=now+.5
                elif op==6 and not (unit or a or b) and self.core.snapshot[1]==2:
                    self.ready|=1<<p.team;ok=True
                    if self.ready==self.humans():
                        self.epoch=(self.epoch+1)&65535;self.ready=0;await self.init();await self.core.rpc(2);self.due=now+.5
                        for peer in self.players:
                            if peer:peer.cache.clear()
                        self.publish(full=True)
            p.ack=seq;p.status=0 if ok else 1;p.cache.append((seq,epoch,bytes(data),p.status))
    async def tick(self,now):
        async with self.lock:
            if self.core.p is None:return
            if now>=self.due:self.due=now+.5;await self.core.rpc(4)
            self.publish()
    async def remove(self,p):
        async with self.lock:
            if p not in self.players:return
            self.players[self.players.index(p)]=None
            if self.service.stop:return
            if not self.humans():await self.core.close();self.core=Core(self.service.worker);self.bots=0;self.ready=0;self.epoch=(self.epoch+1)&65535
            else:
                await self.core.rpc(1,self.humans(),self.bots)
                if self.core.snapshot[1]!=0:await self.core.rpc(5)
                self.publish()
class Service:
    def __init__(self,worker):self.worker=Path(worker);self.tables=[Table(self) for _ in range(4)];self.peers=set();self.handlers=set();self.stop=False
    async def handle(self,r,w):
        p=Peer(r,w)
        if len(self.peers)>=16:w.close();return
        self.peers.add(p);task=asyncio.current_task();self.handlers.add(task);p.sender=asyncio.create_task(p.send_loop());events=collections.deque()
        try:
            while not self.stop:
                header=await asyncio.wait_for(r.readexactly(4),45);n,kind,seq=struct.unpack('<HBB',header)
                if n>176:raise ValueError('Frame bound')
                data=await asyncio.wait_for(r.readexactly(n),3);now=time.monotonic();p.seen=now
                while events and now-events[0]>1:events.popleft()
                events.append(now)
                if len(events)>20:raise ValueError('Rate bound')
                if p.table is None:
                    if kind!=HELLO or len(data)!=3 or data[0]!=PROFILE or data[1]>=4 or data[2]>2:raise ValueError('Bad hello')
                    await self.tables[data[1]].join(p)
                elif kind==ORDER:
                    if n!=6:raise ValueError('Order size')
                    await p.table.order(p,seq,data)
                elif kind==POLL:
                    if n:raise ValueError('Poll size')
                elif kind==RESYNC:
                    if n:raise ValueError('Resync size')
                    async with p.table.lock:p.publish(p.table.core.snapshot,p.table.core.world,True)
                elif kind==VIEW:
                    if n!=3 or data[0]>96 or data[1]>96 or data[0]&7 or data[1]&7:raise ValueError('View bounds')
                    async with p.table.lock:
                        p.view=tuple(data);p.maps.clear();p.map_seen=[None]*16;p.publish(p.table.core.snapshot,p.table.core.world,True)
                elif kind==BYE and not n:break
                else:raise ValueError('Unexpected frame')
        except (OSError,ValueError,asyncio.TimeoutError,asyncio.IncompleteReadError):pass
        finally:
            p.closed=True;p.sender.cancel()
            with contextlib.suppress(asyncio.CancelledError):await p.sender
            if p.table:await p.table.remove(p)
            self.peers.discard(p);self.handlers.discard(task);w.close()
            with contextlib.suppress(OSError):await w.wait_closed()
    async def ticks(self):
        while not self.stop:
            await asyncio.sleep(.5);now=time.monotonic()
            for t in self.tables:
                try:await t.tick(now)
                except (OSError,RuntimeError,asyncio.IncompleteReadError,asyncio.TimeoutError):
                    async with t.lock:
                        for p in t.players:
                            if p:p.writer.close()
                        t.players=[None,None];t.bots=t.ready=0;t.epoch=(t.epoch+1)&65535;await t.core.close();t.core=Core(self.worker)
    async def close(self):
        self.stop=True
        for p in list(self.peers):p.writer.close()
        if self.handlers:
            with contextlib.suppress(asyncio.TimeoutError):await asyncio.wait_for(asyncio.gather(*list(self.handlers),return_exceptions=True),3)
        for t in self.tables:await t.core.close()
async def main_async(a):
    service=Service(a.worker);ticker=asyncio.create_task(service.ticks())
    try:
        async with await asyncio.start_server(service.handle,a.bind,a.port) as server:
            print('RTS profile 5 TCP on',server.sockets[0].getsockname(),flush=True);await server.serve_forever()
    finally:
        ticker.cancel()
        with contextlib.suppress(asyncio.CancelledError):await ticker
        await service.close()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--bind',default='127.0.0.1');p.add_argument('--port',type=int,default=8105);p.add_argument('--worker',type=Path,default=ROOT/'build/rts-worker.exe');a=p.parse_args()
    try:asyncio.run(main_async(a))
    except KeyboardInterrupt:pass
if __name__=='__main__':main()
