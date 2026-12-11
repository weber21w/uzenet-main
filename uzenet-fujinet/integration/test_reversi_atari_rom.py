"""Drive two shipping Reversi ROMs through a shared local Room adapter."""
import argparse,json,socket,subprocess,threading,time
from pathlib import Path
from adapter import read_exact
from reversi_tcp import ReversiGateway
from reversi_wire_fixture import Relay,Atari
p=argparse.ArgumentParser();p.add_argument('--emulator',required=True);args=p.parse_args()
root=Path(__file__).resolve().parents[2];out=root/'build/fujinet/reversi/atari-emulator';out.mkdir(parents=True,exist_ok=True)
relay=Relay();atari=Atari(relay.port);adapter=ReversiGateway("127.0.0.1",relay.port);lock=threading.Lock();failures=[];clients=[]
def freeport():
    with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]
class Client:
    def __init__(self,uid):
        self.uid=uid;self.latest=b'';self.requests=[];self.listener=socket.socket();self.listener.bind(('127.0.0.1',0));self.listener.listen();self.listener.settimeout(20)
        self.thread=threading.Thread(target=self.bridge,daemon=True);self.thread.start()
        apiport=freeport();self.log=(out/f'{uid}.log').open('w')
        self.process=subprocess.Popen([args.emulator,'--headless','--paused','--api-port',str(apiport),'--config',str(out/f'{uid}.cfg')],cwd=out,stdout=self.log,stderr=self.log)
        clients.append(self)
        for _ in range(100):
            try:self.api=socket.create_connection(('127.0.0.1',apiport),.5);break
            except OSError:time.sleep(.1)
        self.api.settimeout(10);self.stream=self.api.makefile('rwb',buffering=0);self.stream.readline()
        self.command('EMU_SET resident_bootloader 0');self.command('LOAD_ROM WAIT '+str(root/'client-programs/fujinet-reversi/default/FN_REVRS.UZE'))
        self.command('SERIAL_SET ROUTE 0');self.command('SERIAL_SET TCP_HOST 127.0.0.1');self.command('SERIAL_SET TCP_PORT '+str(self.listener.getsockname()[1]));self.command('SERIAL_SET TCP_MODE 0');self.command('SERIAL_SET ROUTE 5');self.command('RESUME')
    def bridge(self):
        try:
            with self.listener.accept()[0] as wire:
                wire.settimeout(30)
                while True:
                    op=read_exact(wire,1)[0]
                    if op==0x37:wire.sendall(b'\x38')
                    elif op==0x20:assert read_exact(wire,8)==b'FNREVRS1'
                    elif op==0x26:read_exact(wire,2)
                    elif op==0x35:read_exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==0xf8:
                        req=read_exact(wire,read_exact(wire,1)[0]);self.requests.append(req)
                        with lock:frames=adapter.handle(self.uid,req)
                        for frame in frames:
                            assert frame[3]==0,(req,frame)
                            self.latest=frame[8:];wire.sendall(bytes([0xf8,len(frame)])+frame)
                    else:raise AssertionError(op)
        except EOFError:pass
        except Exception as e:failures.append(repr(e))
    def command(self,text):
        self.stream.write((text+'\n').encode());reply=json.loads(self.stream.readline());assert reply.get('ok')==1,(text,reply);return reply
    def button(self,mask):
        self.command(f'SET_INPUT 0 {mask} 3');time.sleep(.15);self.command('CLEAR_INPUT 0');time.sleep(.15)
    def shot(self,name):self.command('SCREENSHOT '+str(out/name))
def wait(condition):
    deadline=time.monotonic()+12
    while not condition():
        assert not failures,failures
        assert time.monotonic()<deadline,[list(c.latest) for c in clients]
        time.sleep(.1)
    time.sleep(.3)
try:
    a=Client(101);time.sleep(3);a.button(64);a.shot('fuji-menu.bmp');a.button(256)
    wait(lambda:len(a.latest)==82 and a.latest[0]==1)
    a.shot('atari-opening.bmp');cx,cy=3,2;moves=0
    while not (len(a.latest)==82 and a.latest[0]==2):
        assert not atari.errors,atari.errors
        if a.latest[0]!=1 or a.latest[1]!=a.latest[2]:time.sleep(.2);continue
        rev=a.latest[4];hints=a.latest[72:80]
        square=next(i for i in range(64) if hints[i//8]&(1<<(i%8)))
        x,y=square%8,square//8
        while cx!=x:a.button(128 if cx<x else 64);cx+=1 if cx<x else -1
        while cy!=y:a.button(32 if cy<y else 16);cy+=1 if cy<y else -1
        a.button(256);wait(lambda:a.latest[4]!=rev or a.latest[0]==2);moves+=1
        if moves==8:a.shot('atari-midgame.bmp')
    wait(lambda:atari.done.is_set())
    assert not atari.errors,atari.errors
    assert a.latest[8:72]==bytes(atari.board)
    a.shot('atari-result.bmp')
    atari.again.set();a.button(256);wait(lambda:a.latest[0]==1)
    assert a.latest[8:72].count(0)==60
    a.shot('atari-rematch.bmp');a.button(4)
    wait(lambda:not adapter.peers)
    print('PASS: actual ROM vs independent Atari-protocol peer, complete match, identical board, rematch and leave')
finally:
    for c in clients:
        try:c.command('QUIT')
        except Exception:pass
        try:c.process.wait(timeout=3)
        except subprocess.TimeoutExpired:c.process.terminate();c.process.wait()
        c.listener.close();c.thread.join(timeout=2);c.log.close()
        (out/f'{c.uid}-requests.json').write_text(json.dumps([list(x) for x in c.requests],indent=2))

    adapter.close();atari.close();relay.close()
