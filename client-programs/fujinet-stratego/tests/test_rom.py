"""Run the actual AVR client with shared HTTP authority and direct-HTTP peers."""
import sys,os,json,re,socket,threading,subprocess,time,random
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from stratego_engine import *
from stratego_rules import *
from stratego_service import GameService,handler,ThreadingHTTPServer
from stratego_adapter import StrategoAdapter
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
    service=GameService(StrategoEngine(rng=random.Random(197)));http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start();adapter=StrategoAdapter(http.server_port)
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
                    elif op==0x20:assert exact(wire,8)==b'FNSTRAT1'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==248:
                        req=exact(wire,exact(wire,1)[0]);requests.append(list(req));replies=adapter.handle('avr',req)
                        assert replies and replies[0][3]==0,(list(req),replies)
                        if drop[0] and req[3]==MOVE:drop[0]=False;continue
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
        mapping=(ROOT/'default/stratego.map').read_text();symbols={n:int(a,16)&4095 for n,a in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+',mapping)}
        def value(n):return cmd('READ_MEM SRAM %d 1'%symbols[n])['values'][0]
        def state():return bytes(cmd('READ_MEM SRAM %d 160'%symbols['state'])['values'])
        def packed():return bytes(cmd('READ_MEM SRAM %d 120'%symbols['game'])['values'])
        def board():
            data=packed();b=Board();b.board=list(data[:100]);b.frm=list(data[100:102]);b.to=list(data[102:104]);b.repeat=list(data[104:106]);b.turn,b.winner,b.phase,b.ready=data[106:110];b.battle=list(data[110:116]);b.moves=int.from_bytes(data[116:118],'little');b.quiet=int.from_bytes(data[118:120],'little');return b
        def button(mask):cmd(f'SET_INPUT 0 {mask} 16');time.sleep(.5);cmd('CLEAR_INPUT 0');time.sleep(.25)
        def wait(f,timeout=25):
            end=time.monotonic()+timeout
            while not f():
                assert not errors,errors
                assert time.monotonic()<end,('timeout',state().hex(),{n:value(n) for n in ('joined','busy','error','cursorX','cursorY','curtain','actionReady')})
                time.sleep(.08)
        def settle():wait(lambda:not value('busy') and not value('pending'))
        def shot(name):
            wait(lambda:not value('redraw'));time.sleep(.08);cmd('SCREENSHOT '+str(out/(name+'.bmp')));Image.open(out/(name+'.bmp')).save(out/(name+'.png'));(out/(name+'.bmp')).unlink()
        def quit_game():button(4);wait(lambda:value('pauseMenu')==1);button(32);button(256);wait(lambda:not value('joined'))
        cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_STRAT.UZE'));cmd('LOAD_SYMBOLS '+str(ROOT/'default/stratego.elf'))
        cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5');cmd('RESUME');time.sleep(.8);shot('menu')
        def goto(z):
            for name,dst,less,more in [('cursorX',z%10,64,128),('cursorY',z//10,16,32)]:
                while value(name)!=dst:
                    old=value(name);button(more if dst>old else less);assert value(name)==old+(1 if dst>old else -1)
        def pick_move():
            args,_=choose_bot(board(),1,197);assert args is not None;a,d=args;goto(a);button(256);assert value('source')==a;goto(d);button(256);assert value('actionReady');return args
        button(8);wait(lambda:value('joined'));assert board().phase==SETUP;shot('army-setup')
        before=board().board[:];goto(60);button(256);goto(61);button(256);assert value('actionReady');beforeSwap=packed();button(4);assert value('pauseMenu');shot('game-menu');time.sleep(.3);assert packed()==beforeSwap;button(256);assert value('actionReady');button(1);assert value('source')==255
        goto(60);button(256);goto(61);button(256);button(8);assert board().board[60]==before[61] and board().board[61]==before[60]
        before=board().board[:];button(512);assert board().board[:40]==before[:40] and board().board[60:]!=before[60:];shot('shuffled-setup')
        button(8);wait(lambda:board().phase==PLAYING);shot('battle')
        vram=int(re.search(r'(0x[0-9a-fA-F]+)\s+vram\b',mapping)[1],16)&4095;flashes=set()
        for _ in range(20):
            offset=(2+value('cursorY')*2)*32+value('cursorX')*2;flashes.add(cmd('READ_MEM SRAM %d 1'%(vram+offset))['values'][0]);time.sleep(.05)
        assert len(flashes)>=2,'Cursor did not flash'
        for _ in range(3):
            if board().phase!=PLAYING:break
            wait(lambda:board().turn==0 or board().phase==WON);pick_move();button(8);wait(lambda:board().turn==0 or board().phase==WON,35)
        shot('local-bot-battle');quit_game()
        button(128);assert value('mode')==1;button(8);wait(lambda:value('joined'));assert value('curtain');shot('hotseat-handoff');button(256);assert not value('curtain');button(8);assert value('curtain') and value('setupSeat')==1;button(256);shot('blue-setup');button(8);assert value('curtain') and board().phase==PLAYING;button(256);pick_move();button(8);assert value('curtain');shot('hotseat-battle-handoff');quit_game()
        button(128);assert value('mode')==2;button(8);wait(lambda:value('joined'));settle();assert state()[0]==WAIT;assert not value('curtain')
        friend=peer();assert friend[1]==1;wait(lambda:state()[0]==SETUP);settle();assert all(v&15==15 for v in state()[14:54]);shot('online-setup')
        peer(SWAP,args=[0,1]);peer(READY);wait(lambda:state()[5]==2);settle();button(8);wait(lambda:state()[0]==PLAYING);settle();shot('online-battle')
        pick_move();drop[0]=True;button(8);wait(lambda:value('error')==1,15);assert len([r for r in requests if r[3]==MOVE])==1
        button(8);wait(lambda:not value('error') and not value('busy'));wait(lambda:board().turn==1);settle();t=service.engine.tables[0];assert list(state()[14:114])==[view(v,0) for v in t.board.board]
        button(4);assert value('pauseMenu');args,_=choose_bot(t.board,1,197);peer(MOVE,args=args);wait(lambda:board().turn==0);assert value('pauseMenu');shot('online-game-menu');button(256);shot('recovered-battle');quit_game();peer(LEAVE)
        button(32);button(128);assert value('table')==1;button(8);wait(lambda:value('joined'));settle();button(2);wait(lambda:value('setup'));button(32);button(256);assert value('localBots')==2
        for _ in range(3):button(32)
        button(128);button(32);button(64);shot('online-bot-options');button(1);settle();wait(lambda:state()[10]==2);button(8);wait(lambda:state()[0]==SETUP);settle();assert state()[5]==2;button(8);wait(lambda:state()[0]==PLAYING);settle();pick_move();button(8);wait(lambda:board().turn==0 and int.from_bytes(state()[126:128],'little')>=2);settle();shot('online-bot-battle');quit_game();assert not errors,errors
        (out/'requests.json').write_text(json.dumps(requests));print('AVR: army swap and shuffle, ready/locks, hidden ranks, hotseat privacy, white cursor, legal destinations, local/online bots, Back/Quit and dropped move recovery: PASS')
        cmd('QUIT');process.wait(10)
    finally:
        if api:api.close()
        if process and process.poll() is None:process.terminate();process.wait(10)
        stop.set();botworker.join(5);listener.close();http.shutdown();http.server_close()
if __name__=='__main__':run()
