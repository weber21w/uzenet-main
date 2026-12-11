"""Exercise the real pinned Fujirkle server through Room framing."""
import os,socket,struct,subprocess,threading,time
from pathlib import Path
from adapter import serve,read_exact
from farkle_adapter import FarkleAdapter
root=Path(__file__).resolve().parents[2]
with socket.socket() as reserve:
    reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
with (root/'build/fujinet/fujirkle/adapter-test.log').open('w') as log:
    process=subprocess.Popen([str(root/'build/fujinet/fujirkle/fujirkle-local')],env={**os.environ,'PORT':str(port),'GO_PROD':'1'},stdout=log,stderr=log)
    room,side=socket.socketpair();room.settimeout(5)
    adapter=FarkleAdapter(port)
    def worker():
        try:serve(side,adapter)
        except EOFError:pass
        finally:side.close()
    thread=threading.Thread(target=worker);thread.start()
    seq=[0,0];last=[0,0]
    def command(seat,op,mask=0,count=0,duplicate=False):
        if not duplicate:
            time.sleep(max(0,.26-(time.monotonic()-last[seat])))
            seq[seat]=(seq[seat]+1)%256
        data=bytes([4,seq[seat],seat,op,0,mask,count])
        room.sendall(struct.pack('!HBH',42,8,len(data))+data)
        uid,tunnel,n=struct.unpack('!HBH',read_exact(room,5));frame=read_exact(room,n)
        assert (uid,tunnel)==(42,8) and n<=248
        assert frame[:4]==bytes([4,seq[seat],seat,0]),frame
        offset,total=struct.unpack_from('<HH',frame,4)
        assert offset==0 and total==len(frame)-8
        last[seat]=time.monotonic();return frame[8:]
    try:
        deadline=time.monotonic()+10
        while True:
            try:
                with socket.create_connection(('127.0.0.1',port),timeout=.2):break
            except OSError:
                assert process.poll() is None and time.monotonic()<deadline
                time.sleep(.1)
        command(0,1);command(1,1);command(0,2);command(1,2)
        deadline=time.monotonic()+15
        while True:
            states=[command(i,1) for i in (0,1)]
            if states[0][63]>0:break
            assert time.monotonic()<deadline
        rolled=False;banked=0
        deadline=time.monotonic()+180
        while states[0][63]!=99:
            assert time.monotonic()<deadline,'Game did not finish'
            active=next(i for i in (0,1) if states[i][64]==0)
            s=states[active]
            if s[67]:
                count=len(s[71:78].split(b'\0')[0]);mask=sum(1<<n for n in range(count) if s[85+n]==49)
                assert mask
                op=4 if rolled else 3
                reply=command(active,op,mask,count)
                assert command(active,op,mask,count,True)==reply
                if op==4:banked+=1
                rolled=True
            else:time.sleep(.3)
            states=[command(i,1) for i in (0,1)]
        assert banked>0 and max(struct.unpack_from('<H',states[0],110+13*i)[0] for i in (0,1))>=10000
        deadline=time.monotonic()+10
        while command(0,1)[63]==99:
            assert time.monotonic()<deadline;time.sleep(.3)
        assert command(1,1)[63]==0
        for seat in (0,1):assert command(seat,5)==b''
        command(0,1);assert command(1,1)[0]==2
        assert adapter.handle(42,b'bad')==[]
        assert adapter.handle(43,bytes([4,1,0,3,0,63,1]))[0][3]==1
        print('PASS: Room framing, ready, keep/roll, bank, complete 10000-point game, final round, rematch lobby, duplicate suppression, leave/rejoin, invalid mask')
    finally:
        room.close();thread.join(timeout=5);process.terminate();process.wait(timeout=5)
