"""Exercise the real pinned 5 Card Stud server through Room framing."""
import os,socket,struct,subprocess,threading,time
from pathlib import Path
from adapter import serve,read_exact
from stud_adapter import StudAdapter,MOVES
root=Path(__file__).resolve().parents[2]
with socket.socket() as reserve:
    reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
with (root/'build/fujinet/5cardstud/adapter-test.log').open('w') as log:
    process=subprocess.Popen([str(root/'build/fujinet/5cardstud/5cardstud-local')],env={**os.environ,'PORT':str(port),'GO_PROD':'1'},stdout=log,stderr=log)
    room,side=socket.socketpair();room.settimeout(5)
    adapter=StudAdapter(port)
    def worker():
        try:serve(side,adapter)
        except EOFError:pass
        finally:side.close()
    thread=threading.Thread(target=worker);thread.start()
    seq=[0,0];last=[0,0]
    def command(seat,op,arg=0,duplicate=False):
        if not duplicate:
            time.sleep(max(0,.26-(time.monotonic()-last[seat])))
            seq[seat]=(seq[seat]+1)%256
        data=bytes([3,seq[seat],seat,op,0,arg])
        room.sendall(struct.pack('!HBH',42,8,len(data))+data)
        result=bytearray()
        while True:
            uid,tunnel,n=struct.unpack('!HBH',read_exact(room,5));frame=read_exact(room,n)
            assert (uid,tunnel)==(42,8) and n<=248
            assert frame[:4]==bytes([3,seq[seat],seat,0]),frame
            offset,total=struct.unpack_from('<HH',frame,4);assert offset==len(result)
            result.extend(frame[8:])
            if len(result)==total:
                last[seat]=time.monotonic();return bytes(result)
    try:
        deadline=time.monotonic()+10
        while True:
            try:
                with socket.create_connection(('127.0.0.1',port),timeout=.2):break
            except OSError:
                assert process.poll() is None and time.monotonic()<deadline
                time.sleep(.1)
        command(0,1);command(1,1)
        rounds=set()
        for turn in range(30):
            states=[command(i,1) for i in (0,1)]
            rounds.add(states[0][81])
            if states[0][81]==5:break
            active=next(i for i in (0,1) if states[i][84]==0)
            s=states[active]
            assert s[176:178]!=b'??' and s[209:211]==b'??'
            offered=[s[88+13*i:90+13*i].decode().upper() for i in range(s[87])]
            code=next(m for m in ('CH','CA','BB','BL','BH') if m in offered)
            arg=MOVES.index(code)
            result=command(active,2,arg)
            assert command(active,2,arg,True)==result
        else:raise AssertionError('Hand did not finish')
        assert rounds=={1,2,3,4,5},rounds
        assert states[0][209:211]!=b'??'
        deadline=time.monotonic()+20
        while command(0,1)[81]==5:
            assert time.monotonic()<deadline
            time.sleep(.3)
        assert command(1,1)[81]==1
        for seat in (0,1):assert command(seat,5)==b''
        command(0,1);assert command(1,1)[153]==2
        assert adapter.handle(42,b'bad')==[]
        assert adapter.handle(43,bytes([3,1,0,2,0,99]))[0][3]==1
        frames=adapter.handle(44,bytes([3,1,0,1,4,0]))
        assert len(frames)==2 and all(f[3]==0 and len(f)<=248 for f in frames)
        assert len(b''.join(f[8:] for f in frames))==385
        frames=adapter.handle(44,bytes([3,1,1,1,4,0]))
        assert len(frames)==2 and len(b''.join(f[8:] for f in frames))==418
        print('PASS: Room framing, two humans, hidden cards, four betting rounds, showdown, duplicate move, next hand, leave/rejoin, eight-player fragmentation, invalid move')
    finally:
        room.close();thread.join(timeout=5);process.terminate();process.wait(timeout=5)
