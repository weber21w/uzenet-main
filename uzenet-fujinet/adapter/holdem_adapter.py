"""Texas Holdem protocol v5 on the bounded FujiNet Room tunnel."""
import http.client
import struct
import time
from urllib.parse import urlencode
from adapter import Adapter

TABLES = ('basement', 'den', 'ai2', 'ai4', 'ai6')
MOVES = ('FO', 'CH', 'CA', 'BL', 'BH', 'RL', 'RH', 'AI')

def validate(data):
    if len(data) < 165 or not 1 <= data[164] <= 8 or len(data) != 165 + 33*data[164]:
        raise ValueError('Invalid player records')
    if data[81] > 5 or data[86] > 1 or data[98] > 5 or data[84] not in (*range(data[164]), 255):
        raise ValueError('Invalid turn')
    for i in range(data[98]):
        if data[99+13*i:101+13*i].decode('ascii').upper() not in MOVES:
            raise ValueError('Invalid move')
    return data


class HoldemAdapter(Adapter):
    def __init__(self, port=8092):
        super().__init__(port)

    def handle(self, uid, request):
        if len(request) != 6 or request[0] != 5 or request[2] > 3:
            return []
        _, seq, seat, command, table, arg = request
        key = (uid, seat)
        now = time.monotonic()
        self.clients = {k:v for k,v in self.clients.items() if now-v[0] < 120}
        prior = self.clients.get(key)
        if prior and prior[1] == request:
            return prior[2]
        status, data = 0, b''
        try:
            if table >= len(TABLES) or command not in (1, 2, 5):
                raise ValueError('Invalid operation')
            if prior and now-prior[0] < .25:
                raise ValueError('Too many requests')
            if not prior and len(self.clients) >= 128:
                raise ValueError('Adapter full')
            path = {1:'state', 2:'move/', 5:'leave'}[command]
            if command == 2:
                if arg >= len(MOVES): raise ValueError('Invalid move')
                path += MOVES[arg]
            query = urlencode({'table':TABLES[table], 'player':f'U{uid}S{seat}', 'bin':1})
            with self.http.open(self.base+'/'+path+'?'+query, timeout=2) as response:
                data = response.read(430)
            data = b'' if command == 5 else validate(data)
        except (OSError, ValueError, http.client.HTTPException):
            status, data = 1, b''
        frames = [bytes([5,seq,seat,status])+struct.pack('<HH',offset,len(data))+data[offset:offset+240]
                  for offset in range(0,max(1,len(data)),240)]
        if len(self.clients) < 128 or key in self.clients:
            self.clients[key] = (now,request,frames)
        return frames
