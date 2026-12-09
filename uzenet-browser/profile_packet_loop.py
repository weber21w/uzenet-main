"""Isolated bridge-loop benchmark: synthetic packets, no accounts or sockets.

Run beside bridge.py on the target host. Exercises its actual packet forwarding
loop and HMAC gateway, with GC callbacks; excludes authentication and WAN delay.
"""
import asyncio, gc, hashlib, hmac, json, statistics, struct, time
from collections import deque
from bridge import Bridge

KEY=bytes(range(32))
MATCH=b'BENCH001'
def stats(values):
    v=sorted(values)
    return dict(count=len(v),median_ms=round(statistics.median(v),3),p99_ms=round(v[int((len(v)-1)*.99)],3),max_ms=round(max(v),3)) if v else dict(count=0)

class Socket:
    def __init__(self):
        self.q=asyncio.Queue();self.ready=asyncio.Event();self.started={};self.delays=[]
    async def recv(self):return await self.q.get()
    async def send(self,data):
        if data[0]==1:self.ready.set()
        else:
            sequence=struct.unpack_from('<I',data,15)[0]
            self.delays.append((time.perf_counter()-self.started.pop(sequence))*1000)
    async def close(self,*args):raise AssertionError(args)

class Writer:
    def __init__(self,reader):self.reader=reader
    def write(self,data):
        ticket=bytearray(68);ticket[:4]=b'UNCT';ticket[4]=6;ticket[6:10]=data[21:25]
        ticket[10:18]=MATCH;ticket[23:26]=bytes([1,3,1]);ticket[32:64]=KEY
        self.reader.feed_data(ticket)
    async def drain(self):pass

class UDP:
    def __init__(self):self.q=deque()
    def send(self,data):
        reply=bytearray(data);reply[4]=0x8a
        reply[-16:]=hmac.digest(KEY,b'\x07'+reply[:-16],hashlib.sha256)[:16]
        self.q.append(bytes(reply))
    def recv(self,n):
        if not self.q:raise BlockingIOError
        return self.q.popleft()

async def run_case(connections,hz):
    gc.collect();pauses=[];started=0
    def callback(phase,info):
        nonlocal started
        if phase=='start':started=time.perf_counter()
        elif started:pauses.append((time.perf_counter()-started)*1000)
    gc.callbacks.append(callback)
    tasks=[];sockets=[]
    try:
        for _ in range(connections):
            ws=Socket();reader=asyncio.StreamReader();sockets.append(ws)
            tasks.append(asyncio.create_task(Bridge.run(None,ws,None,reader,Writer(reader),UDP(),{},0,0)))
            config=b'BENCH001'+bytes(8)+bytes([1,2,1])
            await ws.q.put(b'\x01\x79\x06'+config+b'abcd')
        await asyncio.gather(*(s.ready.wait() for s in sockets))
        start=time.perf_counter()
        for sequence in range(1,hz*5+1):
            p=bytearray(72);p[:4]=b'UNR2';p[4]=11;p[6:14]=MATCH
            struct.pack_into('<II',p,14,sequence,sequence);p[22]=2;p[23]=0xc1
            for ws in sockets:
                ws.started[sequence]=time.perf_counter();await ws.q.put(b'\x02'+p)
            await asyncio.sleep(max(0,start+sequence/hz-time.perf_counter()))
        await asyncio.sleep(.1)
        for task in tasks:
            if task.done():task.result()
        delays=[d for ws in sockets for d in ws.delays]
        assert len(delays)==connections*hz*5
        return dict(connections=connections,packets_per_second=connections*hz,forwarding=stats(delays),gc_pauses=stats(pauses),gc_enabled=gc.isenabled())
    finally:
        gc.callbacks.remove(callback)
        for task in tasks:task.cancel()
        await asyncio.gather(*tasks,return_exceptions=True)

async def main():
    for connections,hz in ((2,40),(8,100)):
        print(json.dumps(await run_case(connections,hz)),flush=True)
if __name__=='__main__':asyncio.run(main())
