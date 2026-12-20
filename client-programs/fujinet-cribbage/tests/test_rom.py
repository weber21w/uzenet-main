"""Run the actual AVR client with shared HTTP authority and direct-HTTP peers."""
import sys,os,json,re,socket,threading,subprocess,time,random
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from cribbage_engine import *
from cribbage_rules import *
from cribbage_service import GameService,handler,ThreadingHTTPServer
from cribbage_adapter import CribbageAdapter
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
    service=GameService(CribbageEngine(rng=random.Random(197)));http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start();adapter=CribbageAdapter(http.server_port)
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
                    elif op==0x20:assert exact(wire,8)==b'FNCRIBB1'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==248:
                        req=exact(wire,exact(wire,1)[0]);requests.append(list(req));replies=adapter.handle('avr',req)
                        assert replies and replies[0][3]==0,(list(req),replies)
                        if drop[0] and req[3]==DISCARD:drop[0]=False;continue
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
        mapping=(ROOT/'default/cribbage.map').read_text();symbols={n:int(a,16)&4095 for n,a in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+',mapping)}
        def value(n):return cmd('READ_MEM SRAM %d 1'%symbols[n])['values'][0]
        def state():return bytes(cmd('READ_MEM SRAM %d 128'%symbols['state'])['values'])
        def packed():return bytes(cmd('READ_MEM SRAM %d 128'%symbols['game'])['values'])
        def board():
            d=packed();b=Board();b.hand=[list(d[:6]),list(d[6:12])];b.keep=[list(d[12:16]),list(d[16:20])];b.crib=list(d[20:24]);b.deck=list(d[24:76]);b.discard=list(d[76:78]);b.played=list(d[78:80]);b.seq=list(d[80:80+d[88]]);b.total,b.passed,b.last=d[89:92];b.history=list(d[92:92+d[108]]);b.owners=list(d[100:100+d[108]]);b.score=list(d[109:111]);b.rear=list(d[111:113]);b.phase,b.dealer,b.turn,b.cut,b.winner=d[113:118];b.round=int.from_bytes(d[118:120],'little');b.stage=d[120];b.event=list(d[121:125]);b.shown=list(d[125:128]);return b
        def button(mask):cmd(f'SET_INPUT 0 {mask} 16');time.sleep(.5);cmd('CLEAR_INPUT 0');time.sleep(.25)
        def wait(f,timeout=25):
            end=time.monotonic()+timeout
            while not f():
                assert not errors,errors
                assert time.monotonic()<end,('timeout',state().hex(),{n:value(n) for n in ('joined','busy','error','choice','selected','curtain','actionReady')})
                time.sleep(.08)
        def settle():wait(lambda:not value('busy') and not value('pending'))
        def shot(name):
            wait(lambda:not value('redraw'));time.sleep(.08);cmd('SCREENSHOT '+str(out/(name+'.bmp')));Image.open(out/(name+'.bmp')).save(out/(name+'.png'));(out/(name+'.bmp')).unlink()
        def quit_game():button(4);wait(lambda:value('pauseMenu')==1);button(32);button(256);wait(lambda:not value('joined'))
        cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_CRIBB.UZE'));cmd('LOAD_SYMBOLS '+str(ROOT/'default/cribbage.elf'))
        cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5');cmd('RESUME');time.sleep(.8);shot('menu')
        def choose(i):
            while value('choice')!=i:button(128)
        def pick_disc():
            b=board();p=0 if value('online') else (0 if value('localBots')==2 else value('localSeat'));args=bot_discard(b,p,1)
            for i in args:choose(i);button(256)
            assert value('actionReady') and value('selected').bit_count()==2;return args
        def host_peg():
            b=board();op,args=bot_peg(b,1);rev=int.from_bytes(state()[7:9],'little') if value('online') else 0;before=packed()
            if op==PLAY:choose(args[0]);button(256);assert value('actionReady');button(8)
            else:button(512)
            if value('online'):wait(lambda:int.from_bytes(state()[7:9],'little')!=rev);settle()
            else:wait(lambda:packed()!=before)
        button(8);wait(lambda:value('joined'));assert board().phase==DISCARDING;shot('discard')
        button(256);wait(lambda:bool(board().discard[1]));assert value('selected')==1,'Bot erased pending discard selection';button(1);pick_disc();before=packed();chosen=value('selected');button(4);shot('game-menu');assert value('pauseMenu');time.sleep(.3);assert packed()==before;button(256);assert value('selected')==chosen;button(1);assert not value('selected');pick_disc();button(8);wait(lambda:board().phase!=DISCARDING)
        wait(lambda:board().turn==0 or board().phase>=SHOW,35);shot('pegging')
        vram=int(re.search(r'(0x[0-9a-fA-F]+)\s+vram\b',mapping)[1],16)&4095;flashes=set()
        for _ in range(20):flashes.add(cmd('READ_MEM SRAM %d 1'%(vram+20*32+1+value('choice')*4))['values'][0]);time.sleep(.05)
        assert len(flashes)>=2
        steps=0
        while board().phase==PEGGING:
            wait(lambda:board().turn==0 or board().phase>=SHOW,35)
            if board().phase!=PEGGING:break
            host_peg();steps+=1;assert steps<20
        assert board().phase==SHOW;shot('show-nondealer');before=board().score[:];pone=board().dealer^1;points=board().shown[0];button(256);assert board().score[pone]==before[pone]+points;shot('show-dealer');button(256);shot('show-crib');button(256);assert board().phase==ROUND;shot('round-summary');scores=board().score[:];dealer=board().dealer;button(256);assert board().round==2 and board().dealer!=dealer and board().score==scores;shot('next-deal');quit_game()
        button(128);assert value('mode')==1;button(8);wait(lambda:value('joined'));assert value('curtain');shot('hotseat-handoff');button(256);pick_disc();button(8);assert value('curtain') and value('localSeat')==1;button(256);pick_disc();button(8);assert board().phase==PEGGING;host_peg();assert value('curtain');quit_game()
        button(128);assert value('mode')==2;button(8);wait(lambda:value('joined'));settle();assert state()[0]==WAIT and not value('curtain');friend=peer();assert friend[1]==1;wait(lambda:state()[0]==DISCARDING);settle();shot('online-discard');pick_disc();chosen=value('selected');peer(DISCARD,args=[0,1]);wait(lambda:state()[19]&2);assert value('selected')==chosen;settle();drop[0]=True;button(8);wait(lambda:value('error')==1,15);assert len([r for r in requests if r[3]==DISCARD])==1;button(8);wait(lambda:not value('error') and not value('busy'));settle();t=service.engine.tables[0];assert state()[43:47]==bytes([255])*4
        steps=0
        while t.phase==PEGGING:
            if t.board.turn==1:op,args=bot_peg(t.board,0);peer(op,args=args)
            else:wait(lambda:state()[2]==0);settle();host_peg()
            steps+=1;assert steps<20
        wait(lambda:state()[0]==SHOW);settle();shot('online-show');assert list(state()[43:47])==t.board.crib
        for stage in range(3):
            before=t.board.score[:];button(256);settle();assert t.board.score==before
            if stage==0:shot('online-count-wait')
            peer(NEXT);wait(lambda:state()[26]==stage+1);settle()
        assert t.phase==ROUND;button(256);settle();peer(NEXT);wait(lambda:state()[0]==DISCARDING);settle();shot('online-next-deal');button(4);shot('online-game-menu');button(256);quit_game();peer(LEAVE)
        button(32);button(128);assert value('table')==1;button(8);wait(lambda:value('joined'));settle();button(2);wait(lambda:value('setup'));button(32);button(256);assert value('localBots')==2
        for _ in range(3):button(32)
        button(128);button(32);button(64);shot('online-bot-options');button(1);settle();wait(lambda:state()[10]==2);button(8);wait(lambda:state()[0]==DISCARDING);settle();pick_disc();button(8);wait(lambda:state()[0]==PEGGING and state()[2]==0,35);settle();host_peg();wait(lambda:state()[27]>=2);settle();shot('online-bot-pegging');quit_game();assert not errors,errors
        (out/'requests.json').write_text(json.dumps(requests));print('AVR: discard selection, bot/peer selection preservation, pegging, white cursor, scoring order and categories, next deal, hotseat privacy, shared humans/bots, Back/Quit and dropped discard recovery: PASS')
        cmd('QUIT');process.wait(10)
    finally:
        if api:api.close()
        if process and process.poll() is None:process.terminate();process.wait(10)
        stop.set();botworker.join(5);listener.close();http.shutdown();http.server_close()
if __name__=='__main__':run()
