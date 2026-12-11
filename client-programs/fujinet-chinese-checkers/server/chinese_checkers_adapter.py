"""UzeNet Room chinese-checkers to shared Chinese Checkers HTTP service; no local game state."""
import http.client
import re
import time


class SessionExpired(ValueError): pass


class ChineseCheckersAdapter:
    def __init__(self, port=8097, clock=time.monotonic):
        if not 1 <= port <= 65535: raise ValueError('Invalid game port')
        self.port=port; self.clock=clock; self.sessions={}

    def get(self, path, limit):
        connection=http.client.HTTPConnection('127.0.0.1',self.port,timeout=2)
        try:
            connection.request('GET',path)
            reply=connection.getresponse(); data=reply.read(limit+1)
            if reply.status==403: raise SessionExpired('Session expired')
            if reply.status!=200 or len(data)>limit: raise ValueError('Game service error')
            return data
        finally: connection.close()

    def handle(self, uid, request):
        if len(request)!=130 or request[0]!=13 or request[2]>3: return []
        seq,seat=request[1:3]; key=(uid,seat); now=self.clock()
        self.sessions={k:v for k,v in self.sessions.items() if now-v[1]<180}
        try:
            if key not in self.sessions:
                if len(self.sessions)>=128: raise ValueError('Chinese Checkers full')
                token=self.get('/session',32).decode('ascii')
                if not re.fullmatch('[0-9a-f]{32}',token): raise ValueError('Invalid session')
                self.sessions[key]=(token,now)
            token=self.sessions[key][0]
            self.sessions[key]=(token,now)
            wire=bytearray(request); wire[2]=0
            data=self.get('/request?session='+token+'&data='+wire.hex(),152)
            if (len(data) not in (8,152) or data[:3]!=bytes([13,seq,0])
                    or data[3]>1 or data[4:8]!=bytes([0,0,len(data)-8,0])):
                raise ValueError('Invalid game reply')
            self.sessions[key]=(token,now)
            return [data[:2]+bytes([seat])+data[3:]]
        except SessionExpired:
            self.sessions.pop(key,None)
            return [bytes([13,seq,seat,1,0,0,0,0])]
        except (OSError,ValueError,UnicodeError,http.client.HTTPException):
            # Preserve the token after uncertain failures; never replay mutations.
            return [bytes([13,seq,seat,1,0,0,0,0])]
