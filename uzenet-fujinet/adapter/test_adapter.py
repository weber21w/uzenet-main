"""Test sidecar framing and two local players against the original game server."""
import os
import socket
import struct
import subprocess
import threading
import time
from pathlib import Path
from adapter import Adapter, serve, read_exact
from local_test import decode_state

root=Path(__file__).resolve().parents[2]
with socket.socket() as reserve:
    reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
with (root/'build/fujinet/fujitzee/adapter-test.log').open('w') as log:
    process=subprocess.Popen([str(root/'build/fujinet/fujitzee/fujitzee-local')],env={**os.environ,'PORT':str(port),'GO_PROD':'0'},stdout=log,stderr=log)
    room,side=socket.socketpair();room.settimeout(5)
    adapter=Adapter(port)
    def worker():
        try: serve(side,adapter)
        except EOFError: pass
        finally: side.close()
    thread=threading.Thread(target=worker);thread.start()
    seq=[0,0]
    def command(seat,op,arg=0,repeat=False):
        if not repeat:seq[seat]=(seq[seat]+1)%256
        data=bytes([1,seq[seat],seat,op,0,arg])
        room.sendall(struct.pack('!HBH',42,8,len(data))+data)
        result=bytearray()
        while True:
            uid,tunnel,n=struct.unpack('!HBH',read_exact(room,5))
            frame=read_exact(room,n)
            assert uid==42 and tunnel==8 and n<=255
            assert frame[:4]==bytes([1,seq[seat],seat,0]),frame
            offset,total=struct.unpack_from('<HH',frame,4)
            assert offset==len(result)
            result.extend(frame[8:])
            if len(result)==total:return decode_state(result) if result else None
    try:
        deadline=time.monotonic()+10
        while True:
            try:
                with socket.create_connection(('127.0.0.1',port),timeout=.2):break
            except OSError:
                assert process.poll() is None and time.monotonic()<deadline
                time.sleep(.1)
        command(0,1);command(1,1);time.sleep(.3)
        command(0,2);command(1,2)
        deadline=time.monotonic()+20
        while True:
            time.sleep(.5)
            states=[command(seat,1) for seat in (0,1)]
            if states[0]['round']==1:break
            assert time.monotonic()<deadline
        active=next(seat for seat in (0,1) if states[seat]['active']==0)
        time.sleep(.3)
        rolled=command(active,3,31)
        assert rolled['rolls']==states[active]['rolls']-1
        assert command(active,3,31,repeat=True)==rolled
        time.sleep(.3)
        category=next(i for i,v in enumerate(rolled['valid_scores']) if v>=0)
        scored=command(active,4,category)
        assert scored['players'][0]['scores'][category]>=0
        time.sleep(.3)
        for seat in (0,1):command(seat,5)
        time.sleep(.3)
        for seat in (0,1):command(seat,1)
        assert len(command(1,1,repeat=True)['players'])==2
        assert adapter.handle(42,b'bad')==[]
        assert adapter.handle(43,bytes([1,1,0,99,0,0]))[0][3]==1
        print('PASS: Room framing, two seats, ready/start, roll/score, duplicate suppression, leave/rejoin, invalid requests')
    finally:
        room.close();thread.join(timeout=5)
        process.terminate()
        try:process.wait(timeout=5)
        except subprocess.TimeoutExpired:process.kill();process.wait()
