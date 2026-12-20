"""Battleships protocol v2 on the bounded FujiNet Room tunnel."""
import http.client
import struct
import time
from urllib.parse import urlencode
from adapter import Adapter

TABLES = ('r1', 'r2', 'ai1', 'ai2', 'ai3', 'test')
SHIP_SIZES = (5, 4, 3, 3, 2)


def valid_ships(ships):
    occupied = set()
    for value, size in zip(ships, SHIP_SIZES):
        if value >= 200:
            return False
        pos, vertical = value % 100, value >= 100
        if (pos // 10 if vertical else pos % 10) + size > 10:
            return False
        cells = {pos + i * (10 if vertical else 1) for i in range(size)}
        if occupied & cells:
            return False
        occupied |= cells
    return len(ships) == 5


def normalize(data):
    if len(data) < 38 or not 1 <= data[0] <= 4:
        raise ValueError('Invalid state header')
    count, status = data[0], data[34]
    if status == 0:
        if len(data) != 59 + 10 * count:
            raise ValueError('Invalid lobby')
        return data
    if status not in (1, 10, 11, 12, 13, 99):
        raise ValueError('Invalid game status')
    # During placement the upstream omits empty board/ship arrays.
    if status == 1 and len(data) == 49 + 10 * count:
        return data[:49] + b''.join(data[49+10*i:59+10*i] + bytes(105) for i in range(count))
    if len(data) != 49 + 115 * count:
        raise ValueError('Invalid game state')
    return data


class BattleshipAdapter(Adapter):
    def __init__(self, port=8089):
        super().__init__(port)

    def handle(self, uid, request):
        if len(request) != 10 or request[0] != 2 or request[2] > 3:
            return []
        _, seq, seat, command, table, *args = request
        key = (uid, seat)
        now = time.monotonic()
        self.clients = {k:v for k,v in self.clients.items() if now-v[0] < 120}
        prior = self.clients.get(key)
        if prior and prior[1] == request:
            return prior[2]
        status, data = 0, b''
        try:
            if table >= len(TABLES) or command not in range(1, 6):
                raise ValueError('Invalid operation')
            if prior and now-prior[0] < .25:
                raise ValueError('Too many requests')
            if not prior and len(self.clients) >= 128:
                raise ValueError('Adapter full')
            path = {1:'state', 2:'ready/', 3:'place/', 4:'attack/', 5:'leave'}[command]
            if command == 2:
                if args[0] > 1: raise ValueError('Invalid ready flag')
                path += str(args[0])
            elif command == 3:
                if not valid_ships(args): raise ValueError('Invalid fleet')
                path += ','.join(map(str, args))
            elif command == 4:
                if args[0] > 99: raise ValueError('Invalid target')
                path += str(args[0])
            query = urlencode({'table':TABLES[table], 'player':self.player_name(uid, seat), 'bin':1, 'v':2})
            with self.http.open(self.base+'/'+path+'?'+query, timeout=2) as response:
                data = response.read(510)
            data = b'' if command == 5 else normalize(data)
        except (OSError, ValueError, http.client.HTTPException):
            status, data = 1, b''
        frames = [bytes([2,seq,seat,status])+struct.pack('<HH',offset,len(data))+data[offset:offset+240]
                  for offset in range(0,max(1,len(data)),240)]
        if len(self.clients) < 128 or key in self.clients:
            self.clients[key] = (now,request,frames)
        return frames
