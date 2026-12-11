"""Exercise the installed sidecar's real --backgammon dispatch and Room frames.
Uses an isolated local socket; never connects to the running Room service.
On Windows without AF_UNIX, only the socket connector is mapped to loopback TCP.
"""
import argparse
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time
from test_online_rom import ROOT,exact
from http_game_fixture import HTTPGame

def run(integration):
    game=HTTPGame()
    output=(ROOT/'default').resolve()
    with tempfile.TemporaryDirectory(prefix='bg-room-',dir=output) as temporary:
        location=Path(temporary).resolve()
        assert location.parent==output  # Bound automatic cleanup to test output.
        endpoint=str(location/'room.sock')
        unix=hasattr(socket,'AF_UNIX')
        with socket.socket(socket.AF_UNIX if unix else socket.AF_INET) as listener:
            listener.bind(endpoint if unix else ('127.0.0.1',0)); listener.listen(); listener.settimeout(10)
            env={**os.environ,'PYTHONDONTWRITEBYTECODE':'1'}; env.pop('UZENET_AUDIT_SOCKET',None)
            with (output/'sidecar-test.log').open('w') as log:
                command=[sys.executable,str(integration/'adapter.py'),'--room-socket',endpoint,'--backgammon','--backgammon-port',str(game.port)]
                if not unix:
                    launcher='''
import http.client, urllib.request, socket, sys, runpy
original=socket.socket
socket.AF_UNIX=0x7fff
port=int(sys.argv[2]); target=sys.argv[1]; gameport=sys.argv[3]
class RoomSocket(original):
    def __init__(self): super().__init__(socket.AF_INET,socket.SOCK_STREAM)
    def connect(self,address):
        assert address=='isolated-room-test'
        return super().connect(('127.0.0.1',port))
def factory(family=socket.AF_INET,*args,**kwargs):
    return RoomSocket() if family==socket.AF_UNIX else original(family,*args,**kwargs)
socket.socket=factory
sys.path.insert(0,str(__import__('pathlib').Path(target).parent))
sys.argv=[target,'--room-socket','isolated-room-test','--backgammon','--backgammon-port',gameport]
runpy.run_path(target,run_name='__main__')
'''
                    command=[sys.executable,'-c',launcher,str(integration/'adapter.py'),str(listener.getsockname()[1]),str(game.port)]
                process=subprocess.Popen(command,cwd=ROOT,env=env,stdout=log,stderr=log,
                    creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
                try:
                    with listener.accept()[0] as room:
                        room.settimeout(10)
                        def rpc(uid,seq,op):
                            time.sleep(.25)
                            request=bytes([9,seq,0,op,0,0,0,0])+bytes(12)
                            room.sendall(struct.pack('!HBH',uid,8,len(request))+request)
                            returned,tunnel,length=struct.unpack('!HBH',exact(room,5))
                            payload=exact(room,length)
                            assert (returned,tunnel)==(uid,8)
                            assert payload[:4]==bytes([9,seq,0,0]),list(payload)
                            assert struct.unpack('<HH',payload[4:8])==(0,len(payload)-8)
                            return payload[8:]
                        first=rpc(0x1234,1,1); assert len(first)==71 and first[0]==0 and first[1]==0
                        second=rpc(0x1235,1,1); assert second[0]==2 and second[1]==1 and second[8]==3
                        assert not rpc(0x1234,2,5)
                        remaining=rpc(0x1235,2,1); assert remaining[0]==5 and remaining[3]==1
                        assert not rpc(0x1235,3,5)
                    process.wait(timeout=5); assert process.returncode==0
                    print('PASS: installed --backgammon sidecar, real Room envelopes, UID isolation, two joins, forfeit and leave')
                finally:
                    if process.poll() is None: process.terminate(); process.wait(timeout=5)
                    game.close()

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--integration',required=True,type=Path);a=p.parse_args();run(a.integration.resolve())
