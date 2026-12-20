"""Run the actual AVR client with shared HTTP authority and direct-HTTP peers."""
import sys,os,json,re,socket,threading,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from blokus_engine import *
from blokus_rules import *
from blokus_service import GameService,handler,ThreadingHTTPServer
from blokus_adapter import BlokusAdapter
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
    service=GameService(BlokusEngine());http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start();adapter=BlokusAdapter(http.server_port)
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
                    elif op==0x20:assert exact(wire,8)==b'FNBLOKU1'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==248:
                        req=exact(wire,exact(wire,1)[0]);requests.append(list(req));replies=adapter.handle('avr',req)
                        assert replies and replies[0][3]==0,(list(req),replies)
                        if drop[0] and req[3]==PLACE:drop[0]=False;continue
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
        mapping=(ROOT/'default/blokus.map').read_text();symbols={n:int(a,16)&4095 for n,a in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+',mapping)}
        def value(n):return cmd('READ_MEM SRAM %d 1'%symbols[n])['values'][0]
        def state():return bytes(cmd('READ_MEM SRAM %d 240'%symbols['state'])['values'])
        def packed():return bytes(cmd('READ_MEM SRAM %d 218'%symbols['game'])['values'])
        def board():
            data=packed();b=Board();b.grid=[(data[z//2]>>((z%2)*4))&15 for z in range(400)];b.used=[int.from_bytes(data[200+p*3:203+p*3],'little') for p in range(4)];b.last=list(data[212:216]);b.passed,b.turn=data[216:218];return b
        def button(mask):cmd(f'SET_INPUT 0 {mask} 16');time.sleep(.5);cmd('CLEAR_INPUT 0');time.sleep(.25)
        def wait(f,timeout=25):
            end=time.monotonic()+timeout
            while not f():
                assert not errors,errors
                assert time.monotonic()<end,('timeout',state().hex(),{n:value(n) for n in ('joined','busy','error','piece','cursorX','cursorY','actionReady')})
                time.sleep(.08)
        def settle():wait(lambda:not value('busy') and not value('pending'))
        def shot(name):
            wait(lambda:not value('redraw'));time.sleep(.08);cmd('SCREENSHOT '+str(out/(name+'.bmp')));Image.open(out/(name+'.bmp')).save(out/(name+'.png'))
        def goto(r,c):
            for name,dst,less,more in [('cursorX',c,64,128),('cursorY',r,16,32)]:
                while value(name)!=dst:
                    old=value(name);expected=old+(1 if dst>old else -1)
                    for _ in range(3):
                        button(more if dst>old else less)
                        if value(name)==expected:break
                        assert value(name)==old
                    assert value(name)==expected
        def quit_game():button(4);wait(lambda:value('pauseMenu')==1);button(32);button(256);wait(lambda:not value('joined'))
        cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_BLOKU.UZE'));cmd('LOAD_SYMBOLS '+str(ROOT/'default/blokus.elf'))
        cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5');cmd('RESUME');time.sleep(.8);shot('menu')
        # Default human plus three local bots. First piece has valid corner preview.
        button(8);wait(lambda:value('joined')==1);assert value('previewOK');shot('practice')
        button(256);assert value('actionReady');before=packed();button(4);assert value('pauseMenu');shot('game-menu');time.sleep(.3);assert packed()==before;button(256);assert value('actionReady')
        button(1);assert not value('actionReady');button(512);assert value('orientation')==1;button(2);assert value('orientation')==5;shot('rotated-preview');button(2);button(512);button(512);button(512);assert value('orientation')==0
        button(256);button(8);wait(lambda:board().turn==0 and sum(board().used)>0,45);shot('local-bot-round');assert all(board().used)
        # Same-color edge contact must fail, and placed pieces leave the rack.
        assert not value('actionReady');quit_game()
        # Four human hotseat: legal orientation and placement for each corner.
        button(128);assert value('mode')==1;button(8);wait(lambda:value('joined')==1)
        def place_candidate():
            k,o,r,c=next(board().candidates())
            while value('piece')!=k:button(1024)
            while value('orientation')&3 != o&3:button(512)
            if (value('orientation')&4)!=(o&4):button(2)
            goto(r,c);wait(lambda:value('previewOK'));button(256);assert value('actionReady');button(8)
        for p in range(4):
            assert board().turn==p;place_candidate();wait(lambda:board().turn==(p+1)%4)
        shot('four-player');quit_game()
        # Online host reserves a bot, HTTP friend takes P3, then fills remaining seat.
        button(128);assert value('mode')==2;button(8);wait(lambda:value('joined')==1);settle();assert state()[0]==WAIT
        button(2);wait(lambda:value('setup')==1);button(32);button(256);assert value('localBots')==2
        for _ in range(3):button(32)
        button(64);button(32);button(64);shot('online-bot-options');button(1);settle();wait(lambda:state()[10]==2)
        friend=peer();assert friend[1]==2;wait(lambda:state()[9]==5);settle();button(8);wait(lambda:state()[0]==PLAYING);settle();assert state()[10]==10;shot('online')
        # Lost placement reply is recovered by STATE without sending placement twice.
        drop[0]=True;place_candidate();wait(lambda:value('error')==1,15);assert len([r for r in requests if r[3]==PLACE])==1
        button(8);wait(lambda:not value('error') and not value('busy'));wait(lambda:board().turn==2);settle();t=service.engine.tables[0];assert board().grid==t.board.grid
        button(4);assert value('pauseMenu');(op,args),_=choose_bot(t.board,0,197);peer(op,args=args);wait(lambda:board().turn==0);assert value('pauseMenu');shot('online-game-menu');button(256);shot('mixed-bot-round')
        quit_game();peer(LEAVE);assert not errors,errors
        (out/'requests.json').write_text(json.dumps(requests));print('AVR: local bots, rack, rotate/flip, preview/cancel, four-human placement, bordered Back/Quit, mixed HTTP/UzeNet bots, lost reply: PASS')
        cmd('QUIT');process.wait(10)
    finally:
        if api:api.close()
        if process and process.poll() is None:process.terminate();process.wait(10)
        stop.set();botworker.join(5);listener.close();http.shutdown();http.server_close()
if __name__=='__main__':run()
