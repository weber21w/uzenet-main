"""Exercise the real pinned Texas Holdem server through Room framing."""
import os,socket,struct,subprocess,threading,time
from pathlib import Path
from adapter import serve,read_exact
from holdem_adapter import HoldemAdapter,MOVES
root=Path(__file__).resolve().parents[2]
with socket.socket() as reserve:
    reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
with (root/'build/fujinet/texasholdem/adapter-test.log').open('w') as log:
    process=subprocess.Popen([str(root/'build/fujinet/texasholdem/texasholdem-local')],env={**os.environ,'PORT':str(port),'GO_PROD':'1'},stdout=log,stderr=log)
    room,side=socket.socketpair();room.settimeout(5)
    adapter=HoldemAdapter(port)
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
        data=bytes([5,seq[seat],seat,op,0,arg])
        room.sendall(struct.pack('!HBH',42,8,len(data))+data)
        result=bytearray()
        while True:
            uid,tunnel,n=struct.unpack('!HBH',read_exact(room,5));frame=read_exact(room,n)
            assert (uid,tunnel)==(42,8) and n<=248
            assert frame[:4]==bytes([5,seq[seat],seat,0]),frame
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
            board=states[0][87:98].split(b'\0')[0]
            assert len(board)=={1:0,2:6,3:8,4:10,5:10}[states[0][81]],(states[0][81],board)
            if states[0][81]==5:break
            active=next(i for i in (0,1) if states[i][84]==0)
            s=states[active]
            assert s[187:189]!=b'??' and s[220:222]==b'??'
            offered=[s[99+13*i:101+13*i].decode().upper() for i in range(s[98])]
            code=next(m for m in ('CH','CA','BL','BH') if m in offered)
            arg=MOVES.index(code)
            result=command(active,2,arg)
            assert command(active,2,arg,True)==result
        else:raise AssertionError('Hand did not finish')
        assert rounds=={1,2,3,4,5},rounds
        assert states[0][220:222]!=b'??'
        deadline=time.monotonic()+20
        while command(0,1)[81]==5:
            assert time.monotonic()<deadline
            time.sleep(.3)
        assert command(1,1)[81]==1
        for _ in range(3):
            states=[command(i,1) for i in (0,1)]
            if states[0][81]==5:break
            active=next(i for i in (0,1) if states[i][84]==0)
            s=states[active]
            assert b'ai' in [s[99+13*i:101+13*i] for i in range(s[98])]
            command(active,2,MOVES.index('AI'))
        states=[command(i,1) for i in (0,1)]
        assert states[0][81]==5 and len(states[0][87:98].split(b'\0')[0])==10
        for seat in (0,1):assert command(seat,5)==b''

        command(0,1);assert command(1,1)[164]==2
        assert adapter.handle(42,b'bad')==[]
        assert adapter.handle(43,bytes([5,1,0,2,0,99]))[0][3]==1
        frames=adapter.handle(44,bytes([5,1,0,1,4,0]))
        assert len(frames)==2 and all(f[3]==0 and len(f)<=248 for f in frames)
        assert len(b''.join(f[8:] for f in frames))==396
        frames=adapter.handle(44,bytes([5,1,1,1,4,0]))
        assert len(frames)==2 and len(b''.join(f[8:] for f in frames))==429
        print('PASS: Room framing, two humans, hidden cards, pre-flop/flop/turn/river, community cards, all-in runout, showdown, duplicate move, next hand, leave/rejoin, eight-player fragmentation, invalid move')
    finally:
        room.close();thread.join(timeout=5);process.terminate();process.wait(timeout=5)
