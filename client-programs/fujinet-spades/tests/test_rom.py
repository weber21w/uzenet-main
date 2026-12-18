"""Run the actual AVR client with shared HTTP authority and direct-HTTP peers."""
import sys,os,json,re,socket,threading,subprocess,time,random,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from spades_engine import *
from spades_rules import *
from spades_service import GameService,handler,ThreadingHTTPServer
from spades_adapter import SpadesAdapter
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
    service=GameService(SpadesEngine(rng=random.Random(197)));http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start();adapter=SpadesAdapter(http.server_port)
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(300)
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
                    elif op==0x20:assert exact(wire,8)==b'FNSPADE1'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==248:
                        req=exact(wire,exact(wire,1)[0]);requests.append(list(req));replies=adapter.handle('avr',req)
                        assert replies and replies[0][3]==0,(list(req),replies)
                        if drop[0] and req[3]==BID:drop[0]=False;continue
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
    token=None;peerSeq=0
    def peer(op=STATE,table=0,args=()):
        nonlocal peerSeq,token
        if token is None:token=get('/session').decode()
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
        mapping=(ROOT/'default/spades.map').read_text();symbols={n:int(a,16)&4095 for n,a in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+',mapping)}
        def value(n):return cmd('READ_MEM SRAM %d 1'%symbols[n])['values'][0]
        def state():return bytes(cmd('READ_MEM SRAM %d 192'%symbols['state'])['values'])
        def packed():return bytes(cmd('READ_MEM SRAM %d 256'%symbols['game'])['values']+cmd('READ_MEM SRAM %d 6'%(symbols['game']+256))['values'])
        def board():
            d=packed();b=Board();b.hand=[list(d[p*13:p*13+d[52+p]]) for p in range(4)];b.bids=list(d[56:60]);b.tricks=list(d[60:64]);b.deck=list(d[64:116]);b.trick=list(d[116:116+d[124]]);b.owners=list(d[120:120+d[124]]);b.last=list(d[125:129]) if d[133]<4 else [];b.last_owners=list(d[129:133]) if d[133]<4 else [];b.last_winner=d[133];b.history=list(d[134:134+d[238]]);b.hist_owners=list(d[186:186+d[238]]);b.voids=list(d[239:243]);b.score=list(struct.unpack('<hh',d[243:247]));b.delta=list(struct.unpack('<hh',d[247:251]));b.bags=list(d[251:253]);b.phase,b.dealer,b.turn,b.leader,b.broken,b.trick_no,b.winner=d[253:260];b.round=int.from_bytes(d[260:262],'little');return b
        def button(mask):cmd(f'SET_INPUT 0 {mask} 16');time.sleep(.5);cmd('CLEAR_INPUT 0');time.sleep(.25)
        def wait(f,timeout=25):
            end=time.monotonic()+timeout
            while not f():
                assert not errors,errors
                assert time.monotonic()<end,('timeout',state().hex(),{n:value(n) for n in ('joined','busy','error','choice','bidChoice','curtain','actionReady')})
                time.sleep(.08)
        def settle():wait(lambda:not value('busy') and not value('pending'))
        def shot(name):
            wait(lambda:not value('redraw'));time.sleep(.08);cmd('SCREENSHOT '+str(out/(name+'.bmp')));Image.open(out/(name+'.bmp')).save(out/(name+'.png'));(out/(name+'.bmp')).unlink()
        def quit_game():button(4);wait(lambda:value('pauseMenu')==1);button(32);button(256);wait(lambda:not value('joined'))
        cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_SPADE.UZE'));cmd('LOAD_SYMBOLS '+str(ROOT/'default/spades.elf'))
        cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5');cmd('RESUME');time.sleep(.8);shot('menu')
        def choose(i):
            if i>=7 and value('choice')<7:button(2048)
            if i<7 and value('choice')>=7:button(1024)
            while value('choice')!=i:button(128)
        def select_bid(n):
            while value('bidChoice')!=n:button(16 if n>value('bidChoice') else 32)
            button(256);assert value('actionReady')
        def play_card():
            b=board();c=bot_play(b,1);assert c is not None;choose(b.hand[b.turn].index(c));button(256);assert value('actionReady');before=len(b.history);button(8)
            wait(lambda:len(board().history)>before or board().phase>=ROUND)
            if value('online'):settle()
        button(8);wait(lambda:value('joined'));button(2048);assert value('handPage')==1;wait(lambda:board().phase==BIDDING and board().turn==0,35);assert value('handPage')==1,'Bots reset the hand page';button(1024);shot('bidding');button(2048);assert value('handPage')==1;shot('hand-second-page');button(1024)
        vram=int(re.search(r'(0x[0-9a-fA-F]+)\s+vram\b',mapping)[1],16)&4095;flashes=set()
        for _ in range(20):flashes.add(cmd('READ_MEM SRAM %d 1'%(vram+20*32+1+(value('choice')%7)*4))['values'][0]);time.sleep(.05)
        assert len(flashes)>=2
        select_bid(0);assert value('bidChoice')==0;shot('nil-preview');button(1);n=bot_bid(board(),0,1);select_bid(n);before=packed();button(4);shot('game-menu');assert value('pauseMenu');time.sleep(.3);assert packed()==before;button(256);assert value('actionReady');button(1);assert not value('actionReady');select_bid(n);button(8);wait(lambda:board().phase==PLAYING and board().turn==0,35);shot('trick-play')
        plays=0
        while board().phase==PLAYING:
            wait(lambda:board().turn==0 or board().phase>=ROUND,35)
            if board().phase!=PLAYING:break
            play_card();plays+=1;assert plays<=13
        assert board().phase==ROUND and sum(board().tricks)==13;shot('hand-summary');scores=board().score[:];dealer=board().dealer;button(256);assert board().round==2 and board().dealer==(dealer+1)%4 and board().score==scores;shot('next-deal');quit_game()
        button(128);assert value('mode')==1;button(8);wait(lambda:value('joined'));assert value('curtain');shot('hotseat-handoff')
        for i in range(4):
            assert value('curtain');button(256);select_bid(0 if i==0 else 3);button(8)
        assert board().phase==PLAYING and value('curtain');button(256);play_card();assert value('curtain');shot('hotseat-play-handoff');quit_game()
        button(128);assert value('mode')==2;button(8);wait(lambda:value('joined'));settle();assert state()[0]==WAIT and not value('curtain');button(2);wait(lambda:value('setup'));button(32);button(256);assert value('localBots')==2
        for _ in range(3):button(32)
        button(128);button(32);button(64);shot('online-bot-options');button(1);settle();wait(lambda:state()[10]==2);friend=peer();assert friend[1]==2;wait(lambda:state()[9]==5);settle();button(8);wait(lambda:state()[0]==BIDDING);settle();t=service.engine.tables[0];assert state()[10]==10
        def host_turn():
            end=time.monotonic()+40
            while t.phase in (BIDDING,PLAYING) and t.board.turn!=0:
                assert time.monotonic()<end
                if t.board.turn==2:peer(BID if t.phase==BIDDING else PLAY,args=[bot_bid(t.board,2,1) if t.phase==BIDDING else bot_play(t.board,1)])
                else:time.sleep(.08)
            wait(lambda:state()[2]==0 or state()[0]>=ROUND);settle()
        host_turn();shot('online-bidding');assert list(state()[60:73])==t.board.hand[0];assert all(c==255 for h in board().hand[1:] for c in h)
        select_bid(bot_bid(board(),0,1));drop[0]=True;button(8);wait(lambda:value('error')==1,15);assert len([r for r in requests if r[3]==BID])==1;button(8);wait(lambda:not value('error') and not value('busy'));settle();host_turn();assert t.phase==PLAYING;shot('online-trick')
        play_card()
        end=time.monotonic()+20
        while t.board.turn not in (0,2):assert time.monotonic()<end;time.sleep(.08)
        if t.board.turn==0:host_turn();play_card()
        wait(lambda:t.board.turn==2);button(4);assert value('pauseMenu');before=len(t.board.history);peer(PLAY,args=[bot_play(t.board,1)]);wait(lambda:state()[77]>before);assert value('pauseMenu');shot('online-game-menu');button(256);shot('mixed-partner-trick');quit_game();peer(LEAVE);assert not errors,errors
        (out/'requests.json').write_text(json.dumps(requests));print('AVR: bidding/nil, two-page hands, white cursor, 13 tricks and score summary, dealer rotation, hotseat privacy, mixed human partnerships/bots, Back/Quit and dropped bid recovery: PASS')
        cmd('QUIT');process.wait(10)
    finally:
        if api:api.close()
        if process and process.poll() is None:process.terminate();process.wait(10)
        stop.set();botworker.join(5);listener.close();http.shutdown();http.server_close()
if __name__=='__main__':run()
