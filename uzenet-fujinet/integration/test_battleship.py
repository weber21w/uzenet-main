"""Exercise the real pinned Battleships server through Room framing."""
import os,socket,struct,subprocess,threading,time
from pathlib import Path
from adapter import serve,read_exact
from battleship_adapter import BattleshipAdapter,valid_ships
root=Path(__file__).resolve().parents[2]
with socket.socket() as reserve:
    reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
with (root/'build/fujinet/battleship/adapter-test.log').open('w') as log:
    process=subprocess.Popen([str(root/'build/fujinet/battleship/battleship-local')],env={**os.environ,'PORT':str(port),'GO_PROD':'1'},stdout=log,stderr=log)
    room,side=socket.socketpair();room.settimeout(5)
    adapter=BattleshipAdapter(port)
    def worker():
        try:serve(side,adapter)
        except EOFError:pass
        finally:side.close()
    thread=threading.Thread(target=worker);thread.start()
    seq=[0,0];last=[0,0]
    def command(seat,op,args=(),duplicate=False):
        if not duplicate:
            time.sleep(max(0,.26-(time.monotonic()-last[seat])))
            seq[seat]=(seq[seat]+1)%256
        data=bytes([2,seq[seat],seat,op,5,*args,*([0]*(5-len(args)))])
        room.sendall(struct.pack('!HBH',42,8,len(data))+data)
        result=bytearray()
        while True:
            uid,tunnel,n=struct.unpack('!HBH',read_exact(room,5));frame=read_exact(room,n)
            assert (uid,tunnel)==(42,8) and n<=255
            assert frame[:4]==bytes([2,seq[seat],seat,0]),frame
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
        assert valid_ships([0,10,20,30,40])
        assert not valid_ships([9,10,20,30,40])
        assert not valid_ships([0,0,20,30,40])
        command(0,1);s=command(1,1);assert s[0]==2 and s[34]==0
        command(0,2,[1]);command(1,2,[1])
        deadline=time.monotonic()+20
        while True:
            states=[command(i,1) for i in (0,1)]
            if states[0][34]==1:break
            assert time.monotonic()<deadline
            time.sleep(.3)
        for i in (0,1):
            assert len(states[i])==279
            s=command(i,3,[0,10,20,30,40]);assert s[35]==0
            assert command(i,3,[0,10,20,30,40],duplicate=True)==s
        states=[command(i,1) for i in (0,1)];assert states[0][34]>=10
        positions=[99,0,1,2,3,4,10,11,12,13,20,21,22,30,31,32,40,41]
        cursors=[0,0]
        for turn in range(40):
            active=next(i for i in (0,1) if states[i][36]==0)
            pos=positions[cursors[active]];cursors[active]+=1
            s=command(active,4,[pos]);assert s[34] in (11,12,13,99)
            assert command(active,4,[pos],duplicate=True)==s
            if s[34]==99:break
            states=[command(i,1) for i in (0,1)]
        else:raise AssertionError('Game did not finish')
        assert s[36]==0 and s[44:49]==bytes([0,10,20,30,40])
        for i in (0,1):assert command(i,5)==b''
        command(0,1);s=command(1,1);assert s[0]==2
        assert adapter.handle(42,b'bad')==[]
        assert adapter.handle(43,bytes([2,1,0,4,0,100,0,0,0,0]))[0][3]==1
        # Four-player states span three UART frames (509 bytes).
        seq4=0
        def four(op):
            global seq4
            seq4+=1;time.sleep(.26)
            frames=adapter.handle(44,bytes([2,seq4,0,op,4,1,0,0,0,0]))
            assert all(f[3]==0 and len(f)<=248 for f in frames)
            return b''.join(f[8:] for f in frames),frames
        four(1);four(2)
        deadline=time.monotonic()+15
        while True:
            data,frames=four(1)
            if data[34]==1:break
            assert time.monotonic()<deadline
        assert data[0]==4 and len(data)==509 and len(frames)==3
        assert [struct.unpack_from('<H',f,4)[0] for f in frames]==[0,240,480]
        print('PASS: two players, Room framing, ready, placement, misses/hits/sinks, complete game, winner, duplicate suppression, leave/rejoin, four-player fragmentation, malformed requests')
    finally:
        room.close();thread.join(timeout=5);process.terminate()
        try:process.wait(timeout=5)
        except subprocess.TimeoutExpired:process.kill();process.wait()
