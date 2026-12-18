"""Run the actual AVR client with shared HTTP authority and direct-HTTP peers."""
import sys,os,json,re,socket,threading,subprocess,time,random
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from dominoes_engine import *
from dominoes_rules import *
from dominoes_service import GameService,handler,ThreadingHTTPServer
from dominoes_adapter import DominoesAdapter
from test_rules import packet

from PIL import Image
def exact(s,n):
    data=b''
    while len(data)<n:
        part=s.recv(n-len(data))
        if not part:raise EOFError()
        data+=part
    return data
def run():
    out=ROOT/'default/rom-test';out.mkdir(exist_ok=True)
    service=GameService(DominoesEngine(rng=random.Random(197)));http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start();adapter=DominoesAdapter(http.server_port)
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(90)
    errors=[];requests=[];drop=[False];stop=threading.Event()
    def tick():
        while not stop.wait(.05):service.tick()
    botworker=threading.Thread(target=tick,daemon=True);botworker.start()
    def bridge():
        try:
            with listener.accept()[0] as wire:
                wire.settimeout(180)
                while True:
                    op=exact(wire,1)[0]
                    if op==0x37:wire.sendall(b'\x38')
                    elif op==0x20:assert exact(wire,8)==b'FNDOMIN1'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==248:
                        req=exact(wire,exact(wire,1)[0]);requests.append(list(req));replies=adapter.handle('avr',req)
                        assert replies and replies[0][3]==0,(list(req),replies)
                        if drop[0] and req[3]==PLAY:drop[0]=False;continue
                        for reply in replies:wire.sendall(bytes([248,len(reply)])+reply)
                    else:raise AssertionError('UART '+str(op))
        except EOFError:pass
        except Exception as e:errors.append(repr(e))
    threading.Thread(target=bridge,daemon=True).start()
    from http.client import HTTPConnection
    def get(path):
        c=HTTPConnection('127.0.0.1',http.server_port,timeout=5)
        try:c.request('GET',path);r=c.getresponse();assert r.status==200;return r.read()
        finally:c.close()
    token=get('/session').decode();peerSeq=0
    def peer(op=STATE,table=0,args=()):
        nonlocal peerSeq
        time.sleep(.25);peerSeq+=1;t=service.engine.tables[table];req=packet(peerSeq,op,table,t.revision,args)
        reply=get('/request?session='+token+'&data='+req.hex());assert reply[3]==0,list(reply);return reply[8:]
    with socket.socket() as reserve:reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
    process=None;api=None
    try:
        log=(out/'emulator.log').open('w')
        process=subprocess.Popen(['C:/cuzebox-dev-green-led/cuzebox-timer1.exe','--headless','--paused','--api-port',str(port)],cwd=out,env={**os.environ,'APPDATA':str(out),'LOCALAPPDATA':str(out)},stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        for _ in range(100):
            try:api=socket.create_connection(('127.0.0.1',port),timeout=.5);break
            except OSError:assert process.poll() is None;time.sleep(.1)
        assert api;api.settimeout(15);stream=api.makefile('rwb',buffering=0);stream.readline()
        def cmd(s):
            stream.write((s+'\n').encode());r=json.loads(stream.readline());assert r.get('ok')==1,(s,r);return r
        mapping=(ROOT/'default/dominoes.map').read_text();symbols={n:int(a,16)&4095 for n,a in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+',mapping)}
        def value(n):return cmd('READ_MEM SRAM %d 1'%symbols[n])['values'][0]
        def state():return bytes(cmd('READ_MEM SRAM %d 128'%symbols['state'])['values'])
        def packed():return bytes(cmd('READ_MEM SRAM %d 181'%symbols['game'])['values'])
        def board():
            data=packed();b=Board(2 if data[175]==5 else 4);b.hand=[list(data[4+p*28:4+p*28+data[p]]) for p in range(4)];b.bag=list(data[116:116+data[144]]);b.chain=list(data[145:145+data[173]]);b.turn,b.mask,b.passes,b.winner,b.starter,b.award,b.opening=data[174:181];return b
        def button(mask):cmd(f'SET_INPUT 0 {mask} 16');time.sleep(.5);cmd('CLEAR_INPUT 0');time.sleep(.25)
        def wait(f,timeout=25):
            end=time.monotonic()+timeout
            while not f():
                assert not errors,errors
                assert time.monotonic()<end,('timeout',state().hex(),{n:value(n) for n in ('joined','busy','error','selection','side','curtain','actionReady')})
                time.sleep(.08)
        def settle():wait(lambda:not value('busy') and not value('pending'))
        def shot(name):
            wait(lambda:not value('redraw'));time.sleep(.08);cmd('SCREENSHOT '+str(out/(name+'.bmp')));Image.open(out/(name+'.bmp')).save(out/(name+'.png'));(out/(name+'.bmp')).unlink()
        def quit_game():button(4);wait(lambda:value('pauseMenu')==1);button(32);button(256);wait(lambda:not value('joined'))
        cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_DOMIN.UZE'));cmd('LOAD_SYMBOLS '+str(ROOT/'default/dominoes.elf'))
        cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5');cmd('RESUME');time.sleep(.8);shot('menu')
        def select_play():
            b=board();op,args=choose_bot(b,1)[0]
            if op!=PLAY:return op
            t,end=args;index=b.hand[b.turn].index(t)
            while value('selection')!=index:button(128)
            button(32 if end else 16);assert value('previewOK');button(256);assert value('actionReady');return PLAY
        def local_turn():
            if value('curtain'):button(256)
            op=select_play();before=packed();button(8 if op==PLAY else 512);wait(lambda:packed()!=before);return op
        button(8);wait(lambda:value('joined')==1 and board().turn==0);shot('practice')
        vram=int(re.search(r'(0x[0-9a-fA-F]+)\s+vram\b',mapping)[1],16)&4095
        flashes=set()
        for _ in range(20):flashes.add(cmd('READ_MEM SRAM %d 1'%(vram+22*32+1))['values'][0]);time.sleep(.05)
        assert len(flashes)>=2,'Selected tile did not flash'
        # A playable tile prevents drawing. Preview survives Back and cancels safely.
        assert board().has_move();button(512);assert value('notice')>0
        assert select_play()==PLAY;before=packed();button(4);assert value('pauseMenu');shot('game-menu');time.sleep(.3);assert packed()==before;button(256);assert value('actionReady');button(1);assert not value('actionReady');assert packed()==before
        assert select_play()==PLAY;button(8);wait(lambda:board().turn==0 or board().winner!=NONE,30)
        for _ in range(4):
            if board().winner!=NONE:break
            local_turn();wait(lambda:board().turn==0 or board().winner!=NONE,30)
        shot('local-bot-round');quit_game()
        button(128);assert value('mode')==1;button(32);button(128);assert value('playersChoice')==1;button(8);wait(lambda:value('joined'));assert value('curtain'),'Initial hotseat hand was exposed'
        for _ in range(4):
            local_turn()
            if board().winner!=NONE:break
            assert value('curtain');shot('hotseat-handoff')
        if value('curtain'):button(256)
        shot('four-player');quit_game();button(16);button(128);assert value('mode')==2;button(32)
        for _ in range(4):button(128)
        assert value('table')==4;button(8);wait(lambda:value('joined'));settle();assert state()[0]==WAIT
        button(2);wait(lambda:value('setup'));button(32);button(256);assert value('localBots')==2
        for _ in range(3):button(32)
        button(64);button(32);button(64);shot('online-bot-options');button(1);settle();wait(lambda:state()[10]==2)
        friend=peer(table=4);assert friend[1]==2;wait(lambda:state()[9]==5);settle();button(8);wait(lambda:state()[0]==PLAYING);settle();assert state()[10]==10
        t=service.engine.tables[4]
        def host_turn():
            end=time.monotonic()+35
            while t.board.turn!=0 and t.phase==PLAYING:
                assert time.monotonic()<end
                if t.board.turn==2:
                    op,args=choose_bot(t.board,0)[0];peer(op,table=4,args=args)
                else:time.sleep(.1)
            wait(lambda:board().turn==0 or state()[0]==WON);settle()
        host_turn();shot('online');assert list(state()[52:52+state()[14]])==t.board.hand[0]
        assert all(v==255 for h in board().hand[1:] for v in h)
        while select_play()!=PLAY:
            before=state();button(512);wait(lambda:state()!=before);settle()
        # Suppress exactly one successful placement response.
        drop[0]=True;button(8);wait(lambda:value('error')==1,15);assert len([r for r in requests if r[3]==PLAY])==1
        button(8);wait(lambda:not value('error') and not value('busy'));host_turn();button(4);assert value('pauseMenu');shot('online-game-menu');button(256);shot('mixed-bot-round')
        quit_game();peer(LEAVE,table=4);assert not errors,errors
        (out/'requests.json').write_text(json.dumps(requests));print('AVR: local play and bots, draw guard, preview/cancel, Back/Quit, hotseat privacy, four players, mixed HTTP/UzeNet bots, private hands and dropped reply recovery: PASS')
        cmd('QUIT');process.wait(10)
    finally:
        if api:api.close()
        if process and process.poll() is None:process.terminate();process.wait(10)
        stop.set();botworker.join(5);listener.close();http.shutdown();http.server_close()
if __name__=='__main__':run()
