"""Run the actual AVR client with shared HTTP authority and direct-HTTP peers."""
import sys,os,json,re,socket,threading,subprocess,time,random
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from morris_engine import *
from morris_rules import *
from morris_service import GameService,handler,ThreadingHTTPServer
from morris_adapter import MorrisAdapter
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
    service=GameService(MorrisEngine());http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start();adapter=MorrisAdapter(http.server_port)
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(90)
    errors=[];requests=[];drop=[False];stop=threading.Event()
    def tick():
        while not stop.wait(.05):service.tick()
    botworker=threading.Thread(target=tick,daemon=True);botworker.start()
    def bridge():
        try:
            with listener.accept()[0] as wire:
                wire.settimeout(900)
                while True:
                    op=exact(wire,1)[0]
                    if op==0x37:wire.sendall(b'\x38')
                    elif op==0x20:assert exact(wire,8)==b'FNMORRI1'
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
        mapping=(ROOT/'default/morris.map').read_text();symbols={n:int(a,16)&4095 for n,a in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+',mapping)}
        def value(n):return cmd('READ_MEM SRAM %d 1'%symbols[n])['values'][0]
        def state():return bytes(cmd('READ_MEM SRAM %d 64'%symbols['state'])['values'])
        def packed():return bytes(cmd('READ_MEM SRAM %d 36'%symbols['game'])['values'])
        def board():
            data=packed();b=Board();b.board=list(data[:24]);b.reserve=list(data[24:26]);b.turn,b.phase,b.winner,b.capture,b.quiet=data[26:31];b.moves=int.from_bytes(data[31:33],'little');b.frm,b.to,b.taken=data[33:36];return b
        def button(mask):cmd(f'SET_INPUT 0 {mask} 16');time.sleep(.5);cmd('CLEAR_INPUT 0');time.sleep(.25)
        def wait(f,timeout=25):
            end=time.monotonic()+timeout
            while not f():
                assert not errors,errors
                assert time.monotonic()<end,('timeout',state().hex(),{n:value(n) for n in ('joined','busy','error','cursor','actionReady')})
                time.sleep(.08)
        def settle():wait(lambda:not value('busy') and not value('pending'))
        def shot(name):
            wait(lambda:not value('redraw'));time.sleep(.08);cmd('SCREENSHOT '+str(out/(name+'.bmp')));Image.open(out/(name+'.bmp')).save(out/(name+'.png'));(out/(name+'.bmp')).unlink()
        def quit_game():button(4);wait(lambda:value('pauseMenu')==1);button(32);button(256);wait(lambda:not value('joined'))
        cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_MORRI.UZE'));cmd('LOAD_SYMBOLS '+str(ROOT/'default/morris.elf'))
        cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5');cmd('RESUME');time.sleep(.8);shot('menu')
        xy=[(a,b) for k in (0,3,6) for a,b in ((k,k),(10,k),(20-k,k),(20-k,10),(20-k,20-k),(10,20-k),(k,20-k),(k,10))]
        buttons=[64,128,16,32]
        def neighbor(z,mask):
            x,y=xy[z];best=32767;found=z
            for n,(u,v) in enumerate(xy):
                dx,dy=u-x,v-y;ok=dx<0 if mask==64 else dx>0 if mask==128 else dy<0 if mask==16 else dy>0
                if ok:
                    score=(abs(dx)+abs(dy)*4) if mask in (64,128) else abs(dy)+abs(dx)*4
                    if score<best:best=score;found=n
            return found
        def goto(z):
            start=value('cursor');paths={start:[]};todo=[start]
            for a in todo:
                if a==z:break
                for mask in buttons:
                    n=neighbor(a,mask)
                    if n not in paths:paths[n]=paths[a]+[mask];todo.append(n)
            for mask in paths[z]:
                expected=neighbor(value('cursor'),mask);button(mask);assert value('cursor')==expected
            assert value('cursor')==z
        def place(z):goto(z);button(256);assert value('actionReady');button(8)
        # Local public-board hotseat, mill captures, cancel, menu preservation.
        button(128);assert value('mode')==1;button(8);wait(lambda:value('joined'));shot('placement')
        for z in (0,8,1,9):place(z)
        goto(2);button(256);assert value('actionReady');before=packed();button(4);shot('game-menu');time.sleep(.4);assert packed()==before;button(256);assert value('actionReady');button(1);assert not value('actionReady');button(256);button(8);assert board().capture and board().turn==0;shot('mill-capture');place(8);assert board().turn==1 and board().board[8]==0
        vram=int(re.search(r'(0x[0-9a-fA-F]+)\s+vram\b',mapping)[1],16)&4095;flashes=set()
        for _ in range(20):
            x,y=xy[value('cursor')];flashes.add(cmd('READ_MEM SRAM %d 1'%(vram+(y+2)*32+x))['values'][0]);time.sleep(.05)
        assert len(flashes)>=2,'Cursor did not flash'
        # Finish a whole hotseat game with legal choices from the independent Python client.
        seed=197;shown_slide=False;shown_fly=False
        for n in range(180):
            g=board()
            if g.phase==WON:break
            if not any(g.reserve) and not shown_slide:shot('sliding');shown_slide=True
            if g.flying(g.turn) and not shown_fly:shot('flying');shown_fly=True
            args,seed=choose_bot(g,1,seed);assert args is not None;op,a,b=args
            if op==MOVE:
                goto(a);button(256);assert value('source')==a;goto(b);button(256);assert value('actionReady');button(8)
            else:place(a)
        assert board().phase==WON;shot('game-finished');button(256);assert board().reserve==[9,9];quit_game();print('AVR hotseat complete, including sliding, flying and mill captures',flush=True)
        # Actual local bots through the bot-options UI, fast paced whole game.
        button(128);button(128);assert value('mode')==0
        for _ in range(3):button(32)
        button(256);assert value('setup');button(256);assert value('localBots')==3
        for _ in range(4):button(32)
        button(64);button(32);button(64);shot('local-bot-options');button(1);button(8);wait(lambda:value('joined'));wait(lambda:board().moves>=3);shot('local-bots');wait(lambda:board().phase==WON,75);quit_game();print('AVR local bot match complete',flush=True)
        # UzeNet AVR host with a direct-HTTP human peer and a suppressed reply.
        button(16);button(16);button(16);button(128);button(128);assert value('mode')==2;button(8);wait(lambda:value('joined'));settle();assert state()[0]==WAIT
        token=get('/session').decode();friend=peer();assert friend[1]==1;wait(lambda:state()[0]==PLAYING);settle();shot('online-placement')
        drop[0]=True;place(0);wait(lambda:value('error')==1,15);assert len([r for r in requests if r[3]==PLACE])==1
        button(8);wait(lambda:not value('error') and not value('busy'));wait(lambda:board().turn==1);settle();assert board().board[0]==1
        button(4);before=board().moves;peer(PLACE,args=[8]);wait(lambda:board().turn==0);assert board().moves==before+1 and value('pauseMenu');shot('online-game-menu');button(256)
        place(1);wait(lambda:board().turn==1);peer(PLACE,args=[9]);wait(lambda:board().turn==0);settle();place(2);wait(lambda:board().capture);settle();shot('online-capture');place(8);wait(lambda:board().turn==1);settle();quit_game();peer(LEAVE)
        # Online host reserves the open seat for a Hard bot, no local authority.
        button(32);button(128);assert value('table')==1;button(8);wait(lambda:value('joined'));settle();button(2);wait(lambda:value('setup'));button(32);button(256)
        for _ in range(3):button(32)
        button(128);button(32);button(64);shot('online-bot-options');button(1);settle();wait(lambda:state()[10]==2);button(8);wait(lambda:state()[0]==PLAYING);settle();place(0);wait(lambda:board().moves>=2 and board().turn==0);settle();shot('online-bot-game');quit_game()
        assert not errors,errors;(out/'requests.json').write_text(json.dumps(requests));print('AVR: full hotseat game, placement/sliding/capture, flashing cursor, Back/Quit, full local bot game, shared HTTP/UzeNet peers, Hard bot and suppressed-reply recovery: PASS')
        cmd('QUIT');process.wait(10)
    finally:
        if api:api.close()
        if process and process.poll() is None:process.terminate();process.wait(10)
        stop.set();botworker.join(5);listener.close();http.shutdown();http.server_close()
if __name__=='__main__':run()

