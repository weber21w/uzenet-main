"""Explicit live smoke test: two temporary accounts; no email or game assets."""
import argparse
import asyncio
import json
from pathlib import Path
import secrets
import struct
import sys
from websockets.legacy.client import connect
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'uzenet-api'))
from app import UzeNetApplication

def wire(payload):
    body=bytes([0x30])+payload;crc=0
    for b in body:
        crc^=b
        for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
    return b'\x7e'+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in body+bytes([crc]))+b'\x7e'
def decode(raw):
    out=bytearray();escape=False
    for b in raw[1:-1]:
        if escape:out.append(b^32);escape=False
        elif b==125:escape=True
        else:out.append(b)
    return bytes(out[:-1])
async def main(origin):
    app=UzeNetApplication();users=[];sockets=[]
    try:
        for i in range(2):
            uid=app.store.register('Test'+secrets.token_hex(4),secrets.token_urlsafe(32),None)[0];users.append(uid)
            cookie=app._session_cookie(uid)[1].split(';')[0]
            csrf=app._session({'HTTP_COOKIE':cookie})['csrf']
            ws=await connect(origin.replace('https://','wss://')+'/browser/ws',origin=origin,extra_headers={'Cookie':cookie})
            sockets.append(ws);await ws.send(json.dumps({'csrf':csrf}))
            assert json.loads(await asyncio.wait_for(ws.recv(),15))['transport']=='relay'
        cfg=b'WEBTEST1'+secrets.token_bytes(8)+bytes([1,2,0xc2])
        for ws in sockets:await ws.send(wire(bytes([1,1])+cfg+bytes([2,0])))
        for ws in sockets:assert decode(await asyncio.wait_for(ws.recv(),15))[:3]==b'\xb1\x01\x80'
        async def play(i):
            for f in range(120):
                await sockets[i].send(wire(bytes([(f+2)&255,3])+struct.pack('<H',f+i*1000)))
                reply=decode(await asyncio.wait_for(sockets[i].recv(),5))
                assert reply[:3]==bytes([0xb1,(f+2)&255,0x80]),reply
                assert struct.unpack('<HH',reply[3:])==((0,0) if f<2 else (f-2,f-2+1000))
                await asyncio.sleep(.017)
        await asyncio.gather(play(0),play(1))
        print('PASS: public HTTPS/WebSocket, real account/certificate Identity, Room TLS/UDP relay, 120 exact paired inputs')
    finally:
        for ws in sockets:await ws.close()
        await asyncio.sleep(.5)
        with app.store.connect() as db:
            for uid in users:db.execute('DELETE FROM users WHERE id=?',(uid,))
        print('Removed temporary test accounts and credentials')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--confirm-test-accounts',required=True,action='store_true')
    p.add_argument('--origin',default='https://uzenet.us')
    a=p.parse_args();asyncio.run(main(a.origin))

