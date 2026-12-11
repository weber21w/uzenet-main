"""Fujirkle bounded tunnel-8 adapter, protocol version 4."""
import http.client
import struct
import time
from urllib.parse import urlencode
from urllib.request import build_opener,ProxyHandler
from adapter import NoRedirect
TABLES=('bar','kit','ai2','ai4')

def validate(data):
    if data[64]!=255 and data[64]>=data[0]: raise ValueError('Invalid active player')
    if data[66]>1 or data[67]>3 or data[68]>1: raise ValueError('Invalid flags')
    for offset,alphabet in ((71,b'123456'),(78,b'123456'),(85,b'01'),(92,b'01')):
        value=data[offset:offset+7]
        if value[6] or any(c not in alphabet for c in value.split(b'\0')[0]):
            raise ValueError('Invalid dice field')
    if len(data[71:78].split(b'\0')[0])!=len(data[85:92].split(b'\0')[0]):
        raise ValueError('Invalid selectable mask')

class FarkleAdapter:
    def __init__(self, port=8091):
        self.base = 'http://127.0.0.1:'+str(port)
        self.http = build_opener(ProxyHandler({}), NoRedirect())
        self.clients = {}

    def handle(self, uid, request):
        if len(request) != 7 or request[0] != 4 or request[2] > 3:
            return []
        _, seq, seat, command, table, arg, count = request
        key = (uid, seat)
        now = time.monotonic()
        self.clients = {k:v for k,v in self.clients.items() if now-v[0] < 120}
        prior = self.clients.get(key)
        if prior and prior[1] == request:
            return prior[2]
        status, data = 0, b''
        try:
            if table >= len(TABLES) or command not in range(1,6):
                raise ValueError('Invalid operation')
            if prior and now-prior[0] < .25:
                raise ValueError('Too many requests')
            if not prior and len(self.clients) >= 128:
                raise ValueError('Adapter full')
            path = {1:'state',2:'ready',3:'roll/',4:'bank/',5:'leave'}[command]
            if command in (3,4):
                if not 1 <= count <= 6 or not 0 < arg < (1<<count):
                    raise ValueError('Invalid scoring mask')
                path += ''.join('1' if arg & (1<<i) else '0' for i in range(count))
            query = urlencode({'table':TABLES[table], 'player':f'U{uid}S{seat}', 'bin':1})
            with self.http.open(self.base+'/'+path+'?'+query, timeout=2) as response:
                data = response.read(204)
            if command != 5 and (not data or not 1 <= data[0] <= 8 or len(data) != 99+13*data[0]):
                raise ValueError('Invalid upstream state')
            if command == 5: data = b''
            else: validate(data)
        except (OSError, ValueError, http.client.HTTPException):
            status, data = 1, b''
        frames = [bytes([4,seq,seat,status])+struct.pack('<HH',offset,len(data))+data[offset:offset+240]
                  for offset in range(0,max(1,len(data)),240)]
        if len(self.clients) < 128 or key in self.clients:
            self.clients[key] = (now,request,frames)
        return frames

