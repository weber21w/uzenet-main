"""Explicit public native-path test using two temporary guests and a unique match ID."""
import asyncio
import json
import os
import secrets
import struct
import sys
from urllib.parse import urlsplit
from websockets.legacy.client import connect
from packet_test_client import PacketClient


def wire(payload):
    body = bytes([0x30]) + payload
    crc = 0
    for byte in body:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ (7 if crc & 128 else 0)) & 255
    return b'\x7e' + b''.join(bytes([125, b ^ 32]) if b in (125, 126) else bytes([b])
                             for b in body + bytes([crc])) + b'\x7e'


def decode(raw):
    out = bytearray()
    escaped = False
    for byte in raw[1:-1]:
        if escaped:
            out.append(byte ^ 32); escaped = False
        elif byte == 125: escaped = True
        else: out.append(byte)
    return bytes(out[:-1])


async def main():
    sockets, clients = [], []
    try:
        players = []
        for _ in range(2):
            url = os.environ.get('UZENET_TEST_WSS', 'wss://uzenet.us:8443/browser/packets')
            options = {}
            if os.environ.get('UZENET_TEST_CONNECT_HOST'):
                options['host'] = os.environ['UZENET_TEST_CONNECT_HOST']
                options['server_hostname'] = urlsplit(url).hostname
            ws = await connect(url, origin='https://uzenet.us', **options)
            sockets.append(ws)
            await ws.send(json.dumps({'guest': True, 'protocol': 'packets-v1'}))
            response = json.loads(await asyncio.wait_for(ws.recv(), 15))
            assert response['status'] == 'connected' and response['reset'] is True
            players.append(response['player'])
            clients.append(PacketClient(ws))
        assert players[0] != players[1]
        cfg = ('N' + secrets.token_hex(4)[:7]).upper().encode() + struct.pack('<II', 1, 54321) + bytes([1, 2, 0xc2])
        async def play(i, seats):
            for frame in range(120):
                await clients[i].send(wire(bytes([(frame + 2) & 255, 3]) + struct.pack('<H', frame + i * 1000)))
                reply = decode(await asyncio.wait_for(clients[i].recv(), 5))
                assert reply[:3] == bytes([0xb1, (frame + 2) & 255, 0x80]), reply
                expected = (0, 0) if frame < 2 else tuple(frame - 2 + seats.index(mask) * 1000 for mask in (1, 2))
                assert struct.unpack('<HH', reply[3:]) == expected
                await asyncio.sleep(.017)
        for match in range(2):
            if match: await asyncio.gather(*(client.reset() for client in clients))
            for client in clients: await client.send(wire(bytes([1, 1]) + cfg + bytes([2, 0])))
            seats = []
            for client in clients:
                reply = decode(await asyncio.wait_for(client.recv(), 15))
                assert reply[:3] == b'\xb1\x01\x80'
                seats.append(reply[3])
            assert sorted(seats) == [1, 2]
            await asyncio.gather(*(play(i, seats) for i in range(2)))
        await asyncio.sleep(22)
        assert all(not ws.closed for ws in sockets)
        print('PASS: public native WSS, distinct guests, 240 matching inputs per player, rematch and heartbeat')
    finally:
        for client in clients: await client.close()
        for ws in sockets: await ws.close()


if __name__ == '__main__':
    if '--confirm-live-guests' not in sys.argv:
        raise SystemExit('Use --confirm-live-guests to create two public guest sessions.')
    asyncio.run(asyncio.wait_for(main(), 90))
