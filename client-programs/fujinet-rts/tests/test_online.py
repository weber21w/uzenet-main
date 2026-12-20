import asyncio,contextlib,struct,sys,time,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from rts_server import Service,frame,HELLO,WELCOME,MAP,STATE,ORDER,POLL,RESYNC,BYE,VIEW
class Client:
    def __init__(self,r,w):self.r=r;self.w=w;self.world=bytearray(1024);self.origin=(0,0);self.token=0;self.s=None;self.frames=[]
    async def send(self,k,seq=0,p=b''):self.w.write(frame(k,seq,p));await self.w.drain()
    async def receive(self):
        h=await asyncio.wait_for(self.r.readexactly(4),4);n,k,seq=struct.unpack('<HBB',h);assert n<=176;p=await self.r.readexactly(n);self.frames.append((k,seq,p))
        if k==MAP and tuple(p[3:5])==self.origin and p[5]==self.token:self.world[p[0]*64:(p[0]+1)*64]=p[6:]
        if k==STATE:self.s=p
        return k,p
    async def state(self,condition=lambda s:True):
        for _ in range(120):
            k,p=await self.receive()
            if k==STATE and condition(p):return p
        raise AssertionError('State not reached')
    async def order(self,seq,op,unit=0,a=0,b=0,epoch=None):
        e=int.from_bytes(self.s[4:6],'little') if epoch is None else epoch;await self.send(ORDER,seq,struct.pack('<HBBBB',e,op,unit,a,b));return await self.state(lambda s:s[8]==seq)
    async def close(self):self.w.close();await self.w.wait_closed()
class OnlineTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.service=Service(ROOT/'build/rts-worker.exe');self.server=await asyncio.start_server(self.service.handle,'127.0.0.1',0);self.port=self.server.sockets[0].getsockname()[1];self.ticker=asyncio.create_task(self.service.ticks());self.clients=[]
    async def asyncTearDown(self):
        for c in self.clients:
            with contextlib.suppress(OSError):await c.close()
        await asyncio.sleep(.05);self.ticker.cancel()
        with contextlib.suppress(asyncio.CancelledError):await self.ticker
        self.server.close();await self.server.wait_closed();await self.service.close()
    async def client(self,table=0):
        r,w=await asyncio.open_connection('127.0.0.1',self.port);c=Client(r,w);self.clients.append(c);await c.send(HELLO,0,bytes([5,table,0]));await c.state();return c
    async def test_shared_tcp_commands_resources_and_duplicate(self):
        a=await self.client();b=await self.client();self.assertEqual((a.s[2],b.s[2]),(0,1));await a.state(lambda s:s[1]==1)
        self.assertEqual(len(a.world),1024);self.assertEqual(len([x for x in a.frames if x[0]==MAP]),16)
        self.assertEqual((await a.order(1,1,0,5,10))[9],0);await b.state(lambda s:s[21]==10);self.assertEqual(b.s[20:22],bytes([5,10]))
        self.assertEqual((await b.order(1,1,0,6,10))[9],1)
        self.assertEqual((await a.order(2,2,0,4,9))[9],0);await a.state(lambda s:int.from_bytes(s[12:14],'little')==210)
        await asyncio.sleep(.21);self.assertEqual((await a.order(2,2,0,4,9))[9],0)
        self.assertEqual(int.from_bytes(a.s[12:14],'little'),210);self.assertEqual(a.world[9*32+4],2)
        self.assertEqual((await a.order(3,1,0,5,10,epoch=65500))[9],1)
        self.assertEqual((await b.order(2,1,8,24,11))[9],0);await a.state(lambda s:s[61]==11)
        await a.send(RESYNC);before=len(a.frames);await a.state(lambda s:len([x for x in a.frames[before:] if x[0]==MAP])>=16)
    async def test_recruitment_prices_farming_and_duplicate(self):
        a=await self.client();b=await self.client();await a.state(lambda s:s[1]==1)
        self.assertEqual((await a.order(18,8,5,255))[9],1) # No range yet.
        await asyncio.sleep(.21);self.assertEqual((await a.order(19,11,0,6,10))[9],0)
        await a.state(lambda s:s[124+3]==40 and (s[124+2]&7)==3)
        self.assertEqual((await a.order(20,8,5,4))[9],0) # Train at the real range.
        self.assertEqual((int.from_bytes(a.s[12:14],'little'),int.from_bytes(a.s[16:18],'little')),(85,85))
        await asyncio.sleep(.21);self.assertEqual((await a.order(20,8,5,4))[9],0)
        self.assertEqual(int.from_bytes(a.s[12:14],'little'),85)
        await a.state(lambda s:s[100]==255 and s[20+5*5+3]>0)
        self.assertEqual(a.s[20+5*5+2]&7,5)
        self.assertEqual((await b.order(21,9,8,25,15))[9],0)
        await b.state(lambda s:int.from_bytes(s[18:20],'little')>=110)
        self.assertEqual((await a.order(22,8,3))[9],1) # Knight requires its stable and food budget.
        await asyncio.sleep(.21);self.assertEqual((await a.order(23,9,1,13,11))[9],1) # Only villagers farm.

    async def test_parallel_producers_and_cancel_duplicate(self):
        a=await self.client();b=await self.client();await a.state(lambda s:s[1]==1)
        self.assertEqual((await a.order(30,11,0,6,10))[9],0)
        await a.state(lambda s:s[127]==40)
        self.assertEqual((await a.order(31,8,2,4))[9],0)
        await asyncio.sleep(.21);self.assertEqual((await a.order(32,8,0,0))[9],0)
        self.assertEqual((a.s[100],a.s[164]),(2,0))
        self.assertEqual((a.s[103]>>4,a.s[167]>>4),(4,0));self.assertNotEqual(a.s[103]&15,a.s[167]&15)
        await asyncio.sleep(.21);self.assertEqual((await a.order(33,14,4))[9],0)
        self.assertEqual(int.from_bytes(a.s[12:14],'little'),120)
        await asyncio.sleep(.21);self.assertEqual((await a.order(33,14,4))[9],0)
        self.assertEqual(int.from_bytes(a.s[12:14],'little'),120)
        self.assertEqual((await b.order(34,14,0))[9],1) # Cannot cancel the opponent's queue.
        await a.state(lambda s:s[20+6*5+3]>0)
        await asyncio.sleep(.21);self.assertEqual((await a.order(35,8,2,0))[9],1) # Archer cannot train in a hall.

    async def test_streamed_camera_windows(self):
        a=await self.client();b=await self.client();await a.state(lambda s:s[1]==1)
        t=self.service.tables[0];initial=bytes(a.world)
        for token,origin in enumerate([(24,24),(96,96),(0,0)],1):
            a.origin=origin;a.token=token;before=len(a.frames)
            await a.send(VIEW,token,bytes([*origin,token]))
            await a.state(lambda s:len([p for k,q,p in a.frames[before:] if k==MAP and tuple(p[3:5])==origin and p[5]==token])>=16)
            x,y=origin;expected=b''.join(t.core.world[(y+j)*128+x:(y+j)*128+x+32] for j in range(32))
            self.assertEqual(bytes(a.world),expected)
            self.assertTrue(all(len(p)==70 for k,q,p in a.frames[before:] if k==MAP))
        self.assertEqual(bytes(a.world),initial)
        self.assertEqual(b.origin,(0,0));self.assertEqual(bytes(b.world),initial)
        # World-coordinate orders remain independent of either camera.
        s=await a.order(12,1,0,127,127);self.assertEqual(s[9],0)
        await a.send(VIEW,0,bytes([97,96,9]));self.assertEqual(await asyncio.wait_for(a.r.read(),3),b'')

    async def test_disconnect_rematch_and_server_bot(self):
        a=await self.client();self.assertEqual((await a.order(1,7))[9],0);self.assertEqual(a.s[11],2)
        # Controlled completed-game fixture tests consent/epoch logic, not a network backdoor.
        t=self.service.tables[0]
        async with t.lock:
            s=bytearray(t.core.snapshot);s[1]=2;s[3]=0;t.core.snapshot=bytes(s);t.due=time.monotonic()+3
        await a.state(lambda s:s[1]==2);old=int.from_bytes(a.s[4:6],'little');await asyncio.sleep(.21);self.assertEqual((await a.order(2,6))[9],0);self.assertNotEqual(int.from_bytes(a.s[4:6],'little'),old)
        self.assertEqual(a.s[1],1);self.assertEqual(a.s[11],2)
        await a.send(BYE);self.assertEqual(await asyncio.wait_for(a.r.read(),3),b'')
        c=await self.client();d=await self.client();await c.close();await d.state(lambda s:s[1]==3);self.assertEqual(d.s[10],2)
    async def test_profile_rate_size_and_owner_guards(self):
        r,w=await asyncio.open_connection('127.0.0.1',self.port);w.write(struct.pack('<HBB',177,HELLO,0));await w.drain();self.assertEqual(await r.read(),b'');w.close();await w.wait_closed()
        r,w=await asyncio.open_connection('127.0.0.1',self.port);w.write(frame(HELLO,0,bytes([4,0,0])));await w.drain();self.assertEqual(await r.read(),b'');w.close();await w.wait_closed()
        a=await self.client();self.assertEqual((await a.order(1,7))[9],0)
        await asyncio.sleep(.21);self.assertEqual((await a.order(2,4,1,1,0))[9],1) # friendly target
        await asyncio.sleep(.21);self.assertEqual((await a.order(3,1,16,0,0))[9],1)
        await asyncio.sleep(.21);self.assertEqual((await a.order(4,3,0,127,127))[9],1)
if __name__=='__main__':unittest.main()
