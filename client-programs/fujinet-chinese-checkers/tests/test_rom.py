"""Real AVR client, actual HTTP authority and Room bridge; only Room login is substituted."""
import sys,os,json,re,socket,threading,subprocess,time
from pathlib import Path
from collections import deque,Counter
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from checkers_engine import *
from checkers_service import GameService,handler,ThreadingHTTPServer
from chinese_checkers_adapter import ChineseCheckersAdapter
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
    service=GameService();http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start();adapter=ChineseCheckersAdapter(http.server_port)
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(30)
    errors=[];requests=[];drop=[False];stopBots=threading.Event()
    def tick():
        while not stopBots.wait(.05):service.tick()
    botworker=threading.Thread(target=tick,daemon=True);botworker.start()
    def bridge():
        try:
            with listener.accept()[0] as wire:
                wire.settimeout(180)
                while True:
                    op=exact(wire,1)[0]
                    if op==0x37:wire.sendall(b'\x38')
                    elif op==0x20:assert exact(wire,8)==b'FNCHNCK1'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==248:
                        req=exact(wire,exact(wire,1)[0]);requests.append(list(req));replies=adapter.handle('avr',req)
                        assert replies and replies[0][3]==0,(list(req[:8]),replies)
                        if drop[0] and req[3]==MOVE:drop[0]=False;continue
                        for reply in replies:wire.sendall(bytes([248,len(reply)])+reply)
                    else:raise AssertionError('UART '+str(op))
        except EOFError:pass
        except Exception as e:errors.append(repr(e))
    threading.Thread(target=bridge,daemon=True).start()
    with socket.socket() as reserve:reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
    process=None;api=None
    try:
        log=(out/'emulator.log').open('w')
        process=subprocess.Popen(['C:/cuzebox-dev-green-led/cuzebox-timer1.exe','--headless','--paused','--api-port',str(port)],cwd=out,env={**os.environ,'APPDATA':str(out),'LOCALAPPDATA':str(out)},stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        for _ in range(100):
            try:api=socket.create_connection(('127.0.0.1',port),timeout=.5);break
            except OSError:assert process.poll() is None;time.sleep(.1)
        assert api;api.settimeout(10);stream=api.makefile('rwb',buffering=0);stream.readline()
        def cmd(s):
            stream.write((s+'\n').encode());r=json.loads(stream.readline());assert r.get('ok')==1,(s,r);return r
        symbols={n:int(a,16)&4095 for n,a in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+',(ROOT/'default/checkers.map').read_text())}
        def value(n):return cmd('READ_MEM SRAM %d 1'%symbols[n])['values'][0]
        def state():return bytes(cmd('READ_MEM SRAM %d 144'%symbols['state'])['values'])
        def button(mask):cmd(f'SET_INPUT 0 {mask} 16');time.sleep(.5);cmd('CLEAR_INPUT 0');time.sleep(.25)
        def wait(f,timeout=20):
            end=time.monotonic()+timeout
            while not f():
                assert not errors,errors
                assert time.monotonic()<end,('timeout',state().hex(),{n:value(n) for n in ('joined','busy','error','draftCount','cursor')})
                time.sleep(.08)
        def settle():wait(lambda:not value('busy') and not value('pending'))
        def shot(name):
            cmd('SCREENSHOT '+str(out/(name+'.bmp')));im=Image.open(out/(name+'.bmp'));im.save(out/(name+'.png'))
        def quit_game():
            button(4);wait(lambda:value('pauseMenu')==1);button(32);button(256);wait(lambda:not value('joined'))
        masks=[128,32,2048,64,16,1024]
        def goto(z):
            start=value('cursor');todo=deque([(start,[])]);seen={start}
            while todo:
                a,path=todo.popleft()
                if a==z:
                    for d in path:
                        previous=value('cursor');expected=neighbor(previous,d)
                        for attempt in range(3):
                            button(masks[d])
                            if value('cursor')==expected:break
                            assert value('cursor')==previous,(value('cursor'),previous,expected)
                        assert value('cursor')==expected,(previous,expected,value('cursor'))
                    assert value('cursor')==z,(value('cursor'),z,path)
                    return
                for d in range(6):
                    b=neighbor(a,d)
                    if b is not None and b not in seen:seen.add(b);todo.append((b,path+[d]))
            raise AssertionError('No navigation path')
        cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_CHNCK.UZE'));cmd('LOAD_SYMBOLS '+str(ROOT/'default/checkers.elf'))
        cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5');cmd('RESUME');time.sleep(.8)
        shot('menu')
        for _ in range(3):button(32)
        button(256);wait(lambda:value('setup')==1);assert value('localBots')==8
        button(256);assert value('localBots')==9;button(256);assert value('localBots')==8
        button(32);button(256);assert value('localBots')==8 # inactive P2 stays off
        button(32);button(32);button(256);assert value('localBots')==0;button(256);assert value('localBots')==8
        for _ in range(3):button(32)
        button(128);assert value('botLevel')==2;button(32);button(128);assert value('botSpeed')==2;shot('bot-options')
        button(128);assert value('botSpeed')==0;button(1);wait(lambda:not value('setup'));button(8);wait(lambda:value('joined')==1);shot('practice')
        s=state();path=next(legal_paths(list(s[12:133]),1));goto(path[0]);button(256);assert value('draftCount')==1;goto(path[-1]);button(256);assert value('draftCount')==2
        shot('selected-move')
        saved=state();selected=value('cursor');button(4);wait(lambda:value('pauseMenu')==1);assert value('joined')==1 and value('draftCount')==2;shot('game-menu')
        time.sleep(.5);assert state()==saved;button(256);wait(lambda:not value('pauseMenu'));assert value('draftCount')==2 and value('cursor')==selected
        # At the drafted endpoint the cursor must alternate pure white and gold.
        header=(ROOT/'graphics.h').read_text()
        def constants(name):return list(map(int,re.search(r' '+name+r'\[\] ROM=\{([^}]+)',header)[1].split(',')))
        tilemap=constants('nodeTiles');hx=constants('holeX');hy=constants('holeY')
        mapping=(ROOT/'default/checkers.map').read_text();vram=int(re.search(r'(0x[0-9a-fA-F]+)\s+vram\b',mapping)[1],16)&4095
        samples=set();end=time.monotonic()+1.2
        while time.monotonic()<end:
            samples.add(cmd('READ_MEM SRAM %d 1'%(vram+hy[selected]*32+hx[selected]))['values'][0]);time.sleep(.025)
        assert tilemap[7+1] in samples and tilemap[14+1] in samples,('Cursor did not flash white/gold',samples)
        button(8);wait(lambda:state()[2]==1 and state()[12:133]!=s[12:133]);assert Counter(state()[12:133])==Counter(s[12:133]);shot('computer-reply')
        quit_game()
        for _ in range(3):button(16)
        button(128);button(32)
        for _ in range(3):button(128)
        button(8);wait(lambda:value('joined')==1);assert state()[3]==6;assert sum(bool(p) for p in state()[12:133])==60;shot('six-player')
        quit_game();button(16);button(64)
        button(128);button(128);assert value('mode')==2;button(8);wait(lambda:value('joined')==1);settle()
        with service.lock:
            # Use the real direct HTTP entry point for the second chair below.
            pass
        from http.client import HTTPConnection
        def get(path):
            c=HTTPConnection('127.0.0.1',http.server_port)
            try:c.request('GET',path);r=c.getresponse();assert r.status==200;return r.read()
            finally:c.close()
        token=get('/session').decode()
        def direct(req):return get('/request?session='+token+'&data='+req.hex())
        assert direct(packet(1))[3]==0
        wait(lambda:state()[0]==PLAYING);settle();shot('online')
        with service.lock:
            t=service.engine.tables[0];b=t.board
            path=[INDEX[0,r] for r in (3,1,-1,-3)]
            changes={1:[path[0]],4:[INDEX[0,r] for r in (2,0,-2)]}
            for p,targets in changes.items():
                for i in [i for i,v in enumerate(b) if v==p][:len(targets)]:b[i]=0
                for i in targets:assert not b[i];b[i]=p
            t.bump();rev=t.revision
        wait(lambda:int.from_bytes(state()[7:9],'little')==rev);settle()
        goto(path[0]);button(256);assert value('draftCount')==1, ('first pick',value('cursor'),list(state()[:12]));goto(path[1]);button(256);assert value('draftCount')==2, ('second pick',value('draftCount'),value('cursor'),list(state()[:12]),list(state()[12:133]),path)
        button(1);assert value('draftCount')==1, ('undo',value('draftCount'),value('cursor'),value('error'),list(state()[:12]));button(256);assert value('draftCount')==2
        for z in path[2:]:goto(z);button(256)
        assert value('draftCount')==4;shot('three-hop-draft');drop[0]=True;button(8)
        wait(lambda:value('error')==1,timeout=15);assert t.turn==4;assert t.board[path[-1]]==1;after=t.board[:];assert len([r for r in requests if r[3]==MOVE])==1
        button(8);settle();wait(lambda:state()[2]==4);assert list(state()[12:133])==after;shot('recovered-move')
        time.sleep(.25);peerpath=next(legal_paths(t.board,4));reply=direct(packet(2,MOVE,rev=t.revision,path=peerpath));assert reply[3]==0
        wait(lambda:state()[2]==1);settle();quit_game()
        time.sleep(.25);assert direct(packet(3,LEAVE))[3]==0
        # Six-player shared table: host + direct HTTP friend + four server bots.
        button(32)
        for _ in range(6):button(128)
        assert value('table')==6;button(8);wait(lambda:value('joined')==1);settle();assert state()[0]==WAIT
        button(2);wait(lambda:value('setup')==1);button(256);assert value('localBots')==0 # host locked
        button(32);button(256);assert value('localBots')==2
        for _ in range(5):button(32)
        button(128);assert value('botLevel')==2;button(32);button(64);assert value('botSpeed')==0;shot('online-bot-options')
        button(1);settle();wait(lambda:state()[135]==2);assert state()[136:138]==bytes([2,0])
        time.sleep(.25);friend=direct(packet(4,table=6));assert friend[3]==0 and friend[9]==3
        wait(lambda:state()[9]==5);settle();button(8);wait(lambda:state()[0]==PLAYING);settle();assert state()[135]==58;shot('mixed-online')
        before=state();path=next(legal_paths(list(before[12:133]),1));goto(path[0]);button(256);goto(path[-1]);button(256);button(8)
        wait(lambda:state()[2]==3);settle()
        button(4);wait(lambda:value('pauseMenu')==1);shot('online-game-menu')
        with service.lock:t=service.engine.tables[6];rev=t.revision;path=next(legal_paths(t.board,3))
        time.sleep(.25);assert direct(packet(5,MOVE,6,rev,path))[3]==0
        wait(lambda:state()[2]==1 and int.from_bytes(state()[133:135],'little')>=6);settle();assert value('pauseMenu')==1;button(256);wait(lambda:not value('pauseMenu'));assert Counter(state()[12:133])==Counter(before[12:133]);shot('mixed-bot-round')
        quit_game();time.sleep(.25);assert direct(packet(6,LEAVE,table=6))[3]==0
        assert not errors,errors
        (out/'requests.json').write_text(json.dumps(requests));print('AVR: local practice + computer, gamepad navigation, draft/undo/commit, three-hop online turn, lost reply recovery, direct HTTP peer, leave, bot setup/levels/speeds, host reservation + four online bots, white cursor blink, Back/Quit, online polling through popup: PASS')
        cmd('QUIT');process.wait(10)
    finally:
        if api:api.close()
        if process and process.poll() is None:process.terminate();process.wait(10)
        stopBots.set();botworker.join(5);listener.close();http.shutdown();http.server_close()
if __name__=='__main__':
    from collections import Counter
    run()
