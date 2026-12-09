"""Explicit live test: creates two temporary guest sessions, then disconnects."""
import asyncio,json,struct,sys
from websockets.legacy.client import connect
from test_bridge import wire,decode
async def main():
    sockets=[]
    try:
        for i in range(2):
            ws=await connect('wss://uzenet.us/browser/ws',origin='https://uzenet.us')
            sockets.append(ws);await ws.send(json.dumps({'guest':True}))
            reply=json.loads(await asyncio.wait_for(ws.recv(),15))
            assert reply['status']=='connected' and reply['player'].startswith('Guest')
        cfg=b'GUESTTST'+struct.pack('<II',1,54321)+bytes([1,2,0xc2])
        for ws in sockets:await ws.send(wire(bytes([1,1])+cfg+bytes([2,0])))
        seats=[]
        for ws in sockets:
            reply=decode(await asyncio.wait_for(ws.recv(),15));assert reply[:3]==b'\xb1\x01\x80',reply
            seats.append(reply[3])
        assert sorted(seats)==[1,2]
        async def play(i):
            for f in range(120):
                await sockets[i].send(wire(bytes([(f+2)&255,3])+struct.pack('<H',f+i*1000)))
                reply=decode(await asyncio.wait_for(sockets[i].recv(),5))
                assert reply[:3]==bytes([0xb1,(f+2)&255,0x80]),reply
                expected=(0,0) if f<2 else tuple(f-2+seats.index(mask)*1000 for mask in (1,2))
                assert struct.unpack('<HH',reply[3:])==expected
                await asyncio.sleep(.017)
        await asyncio.gather(play(0),play(1))
        print('PASS: public HTTPS guest sessions, separate seats, matchmaking and 120 matching gameplay inputs')
    finally:
        for ws in sockets:await ws.close()
if __name__=='__main__':
    if '--confirm-live-guests' not in sys.argv:raise SystemExit('Use --confirm-live-guests to test public guest sessions.')
    asyncio.run(main())
