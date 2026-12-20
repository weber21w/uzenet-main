"""Actual Uzebox ROM through UzeNet adapter to a TCP server and independent TCP peer."""
import asyncio,contextlib,json,os,re,socket,struct,subprocess,sys,threading,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'))
from rts_server import Service,frame
from rts_adapter import RtsAdapter
from PIL import Image
def exact(s,n):
    data=b''
    while len(data)<n:
        p=s.recv(n-len(data))
        if not p:raise EOFError()
        data+=p
    return data
class Host:
    def __init__(self):
        self.loop=asyncio.new_event_loop();self.event=threading.Event();self.thread=threading.Thread(target=self.run,daemon=True);self.thread.start();assert self.event.wait(5)
    def run(self):
        asyncio.set_event_loop(self.loop)
        async def start():
            self.service=Service(ROOT/'build/rts-worker.exe');self.server=await asyncio.start_server(self.service.handle,'127.0.0.1',0);self.port=self.server.sockets[0].getsockname()[1];self.ticker=asyncio.create_task(self.service.ticks());self.event.set()
        self.loop.run_until_complete(start());self.loop.run_forever()
    def close(self):
        async def stop():
            self.ticker.cancel()
            with contextlib.suppress(asyncio.CancelledError):await self.ticker
            self.server.close();await self.server.wait_closed();await self.service.close()
        asyncio.run_coroutine_threadsafe(stop(),self.loop).result(5);self.loop.call_soon_threadsafe(self.loop.stop);self.thread.join(5)
class Direct:
    def __init__(self,port,table=0):
        self.s=socket.create_connection(('127.0.0.1',port),3);self.s.settimeout(5);self.seq=0;self.state=None;self.world=bytearray(1024);self.lock=threading.Lock();self.stop=threading.Event();self.s.sendall(frame(1,0,bytes([5,table,0])));self.read()
        def heartbeat():
            while not self.stop.wait(5):
                try:
                    with self.lock:self.s.sendall(frame(6))
                except OSError:return
        self.worker=threading.Thread(target=heartbeat,daemon=True);self.worker.start()
    def read(self,predicate=lambda s:True):
        end=time.monotonic()+40
        while time.monotonic()<end:
            n,k,q=struct.unpack('<HBB',exact(self.s,4));assert n<=176;data=exact(self.s,n)
            if k==3:self.world[data[0]*64:(data[0]+1)*64]=data[6:]
            if k==4:
                self.state=data
                if predicate(data):return data
        raise TimeoutError()
    def order(self,op,u=0,a=0,b=0):
        self.seq=(self.seq+1)&255
        if self.seq==self.state[8]:self.seq=(self.seq+1)&255
        with self.lock:self.s.sendall(frame(5,self.seq,struct.pack('<HBBBB',int.from_bytes(self.state[4:6],'little'),op,u,a,b)))
        r=self.read(lambda s:s[8]==self.seq);assert r[9]==0,list(r[:20]);return r
    def close(self):self.stop.set();self.s.close();self.worker.join(2)
def run(scroll_only=False):
    out=ROOT/'uzebox/default/rom-test';out.mkdir(exist_ok=True);host=Host();adapter=RtsAdapter(host.port);errors=[];requests=[];drop=[False]
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(60)
    def bridge():
        try:
            with listener.accept()[0] as wire:
                wire.settimeout(180)
                while True:
                    op=exact(wire,1)[0]
                    if op==0x37:wire.sendall(b'\x38')
                    elif op==0x20:assert exact(wire,8)==b'FNRTS001'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==248:
                        req=exact(wire,exact(wire,1)[0]);requests.append(list(req));reply=adapter.handle('avr',req)[0];assert reply[3]==0,(list(req),list(reply))
                        if drop[0] and req[3]==2:drop[0]=False;continue
                        wire.sendall(bytes([248,len(reply)])+reply)
                    else:raise AssertionError(op)
        except EOFError:pass
        except Exception as e:errors.append(repr(e))
    threading.Thread(target=bridge,daemon=True).start()
    with socket.socket() as reserve:reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
    process=None;api=None;peer=None
    try:
        log=(out/'emulator.log').open('w');process=subprocess.Popen(['C:/cuzebox-dev-green-led/cuzebox-timer1.exe','--headless','--paused','--api-port',str(port)],cwd=out,env={**os.environ,'APPDATA':str(out),'LOCALAPPDATA':str(out)},stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW)
        for _ in range(100):
            try:api=socket.create_connection(('127.0.0.1',port),.5);break
            except OSError:assert process.poll() is None;time.sleep(.1)
        assert api;api.settimeout(15);stream=api.makefile('rwb',buffering=0);stream.readline()
        def cmd(s):stream.write((s+'\n').encode());r=json.loads(stream.readline());assert r.get('ok')==1,(s,r);return r
        mapping=(ROOT/'uzebox/default/rts.map').read_text();symbols={n:int(a,16)&4095 for n,a in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+',mapping)}
        glyphs=[int(v) for v in re.search(r'\bglyphs\[\] PROGMEM=\{([^}]+)',(ROOT/'uzebox/graphics.h').read_text()).group(1).split(',')]
        def visible_text(x,y,text):
            actual=bytes(cmd(f'READ_MEM SRAM {vram+y*32+x} {len(text)}')['values'])
            return actual==bytes(glyphs[ord(c)-32]+4 for c in text)
        def mem(n,size=1):return bytes(cmd(f'READ_MEM SRAM {symbols[n]} {size}')['values'])
        def value(n):return mem(n)[0]
        def state():return mem('state',176)
        def ready():return value('haveState') and value('haveWelcome') and mem('mapMask',2)==b'\xff\xff'
        def wait(f,timeout=35):
            end=time.monotonic()+timeout
            while not f():
                assert not errors,errors;assert time.monotonic()<end,({n:value(n) for n in ['joined','haveState','busy','pending','awaitingAck','error','cx','cy','command','selected']},state()[:20].hex(),requests[-3:]);time.sleep(.08)
        def button(mask):cmd(f'SET_INPUT 0 {mask} 16');time.sleep(.5);cmd('CLEAR_INPUT 0');time.sleep(.25)
        def shot(name):
            wait(lambda:not value('redraw'));cmd('PAUSE');cmd('RUN_FRAMES 3');wait(lambda:cmd('GET_STATE')['paused'],5)
            for attempt in range(5):
                try:cmd('SCREENSHOT '+str(out/(name+'.bmp')));break
                except AssertionError:
                    if attempt==4:raise
                    time.sleep(.2)
            with Image.open(out/(name+'.bmp')) as capture:capture.save(out/(name+'.png'))
            (out/(name+'.bmp')).unlink();cmd('RESUME')
        def goto(x,y):
            for n,target,minus,plus in [('cx',x,64,128),('cy',y,16,32)]:
                while value(n)!=target:
                    wait(ready);old=value(n);button(plus if old<target else minus)
                    if value(n)==old and not ready():wait(ready);button(plus if old<target else minus)
                    assert value(n)==old+(1 if old<target else -1),(n,old,target,value(n))
        def quit_game():button(4);wait(lambda:value('pauseMenu'));button(32);button(32);button(32);button(256);wait(lambda:not value('joined'))
        cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'uzebox/default/FN_RTS.UZE'));cmd('LOAD_SYMBOLS '+str(ROOT/'uzebox/default/rts.elf'));cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5');cmd('RESUME');time.sleep(.8);shot('menu')
        button(8);wait(ready);assert state()[1]==0;shot('waiting');peer=Direct(host.port);wait(lambda:ready() and state()[1]==1);assert peer.state[2]==1;shot('online-game')
        vram=int(re.search(r'(0x[\da-fA-F]+)\s+vram\b',mapping)[1],16)&4095;flashes=set()
        for _ in range(20):
            offset=(2+(value('cy')-value('vy'))*2)*32+1+(value('cx')-value('vx'))*2;flashes.add(cmd(f'READ_MEM SRAM {vram+offset} 1')['values'][0]);time.sleep(.05)
        assert len(flashes)>=2 and 0 in flashes,'White RAM-tile cursor did not blink'
        if '--menu-only' in sys.argv:
            button(8);wait(lambda:value('trainMenu'))
            for kind in range(12):
                wait(lambda:visible_text(7,3,'TRAIN UNITS'));time.sleep(.6)
                print('Menu probe',kind,{n:value(n) for n in ['screenKind','trainMenu','trainKind','redraw']},visible_text(7,3,'TRAIN UNITS'),flush=True)
                shot('roster-menu-'+str(kind));button(32)
            button(1);quit_game();peer.read(lambda s:s[1]==3);peer.close();peer=None
            print('Actual AVR menu: all twelve roster selections and persistent header: PASS',flush=True);cmd('QUIT');process.wait(10);return
        if '--naval-only' in sys.argv:
            goto(5,9);button(256);assert value('selected')==0
            goto(37,12);button(256);wait(lambda:state()[20:22]==bytes([37,12]),80)
            goto(38,12);button(2);wait(lambda:value('buildMenu'))
            for _ in range(5):button(32)
            assert value('buildKind')==6;shot('dock-build-menu');button(256)
            wait(lambda:state()[124:128]==bytes([38,12,6,40]),40);assert int.from_bytes(state()[12:14],'little')==100;shot('built-dock')
            button(256);wait(lambda:value('trainMenu'));assert value('trainKind')==8
            for kind in range(8,12):
                assert value('trainKind')==kind;shot('naval-menu-'+str(kind));button(32)
            assert value('trainKind')==8;button(256)
            wait(lambda:state()[100]==8 and int.from_bytes(state()[12:14],'little')==40)
            wait(lambda:state()[48]==24 and state()[100]==255,25);button(1)
            goto(state()[45],state()[46]);button(256);assert value('selected')==5;shot('fishing-ship')
            goto(50,15);button(256);wait(lambda:state()[45:47]==bytes([50,15]),40)
            button(512);assert value('command')==5;goto(50,16);button(256)
            wait(lambda:int.from_bytes(state()[16:18],'little')>=110,20);wait(lambda:visible_text(0,24,'FISHING SHIP') and visible_text(16,24,'HP'));shot('fishing-income')
            button(1);wait(lambda:not value('awaitingAck'));assert ((state()[47]>>4)&7)==0
            quit_game();peer.read(lambda s:s[1]==3);peer.close();peer=None
            assert not errors,errors;(out/'naval-requests.json').write_text(json.dumps(requests))
            print('Actual AVR naval: controller-built coastal dock, four ship menus, water launch, fishing ship movement, food income and Stop over real F8/TCP: PASS',flush=True)
            cmd('QUIT');process.wait(10);return
        if not scroll_only:
            goto(5,9);button(256);assert value('selected')==0;goto(5,10);drop[0]=True;button(256);wait(lambda:value('error')==1,15);assert sum(r[3]==2 for r in requests)==1
            button(8);wait(lambda:ready() and not value('error') and state()[21]==10);assert sum(r[3]==2 for r in requests)==1;peer.read(lambda s:s[21]==10);shot('recovered-move')
            button(4);assert value('pauseMenu');peer.order(1,8,24,11);wait(lambda:state()[61]==11);assert value('pauseMenu');wait(lambda:visible_text(11,15,'TRAIN'));shot('online-menu');button(256)
            goto(4,9);button(512);assert value('command')==1;button(256);wait(lambda:int.from_bytes(state()[12:14],'little')==210);shot('chopped-tree')
            goto(6,10);button(512);assert value('command')==2;button(256);wait(lambda:value('buildMenu'));shot('house-build-menu');button(256);wait(lambda:int.from_bytes(state()[12:14],'little')==170);wait(lambda:state()[124]==6 and state()[127]==24);shot('built-house')
            # The archer issues an attack across the map; only the server routes it.
            goto(7,9);button(256);assert value('selected')==2;button(2);assert value('command')==4;goto(26,10);button(256);wait(lambda:(state()[20+2*5+2]>>4)==4 and state()[20+2*5+4]==10);shot('attack-order')
            peer.read(lambda s:(s[20+2*5+2]>>4)==4);assert peer.state[20+2*5+4]==10
            wait(lambda:state()[20+10*5+3]<14,65);shot('ranged-combat');wait(lambda:state()[20+10*5+3]==0 or state()[20+2*5+3]==0,65)
            assert state()[20+10*5+3]==0 and state()[20+2*5+3]>0;shot('ranged-result')
            peer.read(lambda s:s[20+10*5+3]==0);assert peer.state[20+2*5+3]==state()[20+2*5+3]
        else:
            button(256);assert value('selected')==0
        if not scroll_only:
            goto(state()[20],state()[21]);button(256);assert value('selected')==0
            goto(11,13);button(2);wait(lambda:value('buildMenu'))
            button(32);button(32);assert value('buildKind')==3;shot('range-build-menu');button(256)
            wait(lambda:state()[128]==11 and state()[129]==13 and state()[130]==3 and state()[131]==40,40)
            wait(lambda:int.from_bytes(state()[12:14],'little')==90);shot('built-range')
            button(256);wait(lambda:value('trainMenu'));assert value('trainBuilding')==5 and value('trainKind')==2
            wait(lambda:visible_text(7,3,'ARCHERY RANGE'));shot('range-training')
            button(256);wait(lambda:state()[100]==2 and int.from_bytes(state()[12:14],'little')==45)
            button(512);wait(lambda:state()[100]==255 and int.from_bytes(state()[12:14],'little')==90);assert state()[48]==0
            shot('cancelled-training');button(1);button(8);wait(lambda:value('trainMenu'))
            for _ in range(5):button(32)
            assert value('trainKind')==5;wait(lambda:visible_text(7,3,'TRAIN UNITS') and visible_text(4,21,'CHEAP ANTI ARCHER'));shot('training-menu')
            button(32);shot('scout-preview');button(32);shot('trebuchet-preview');button(16);button(16);button(256)
            wait(lambda:int.from_bytes(state()[12:14],'little')==55 and int.from_bytes(state()[16:18],'little')==85)
            wait(lambda:state()[100]==255 and state()[48]>0);shot('trained-skirmisher');button(1)
            goto(state()[45],state()[46]);button(256);assert value('selected')==5;shot('skirmisher-selected')
            # Farm order from controller command cycle; repeat harvest replenishes food.
            goto(state()[20],state()[21]);button(256);assert value('selected')==0
            while value('command')!=5:button(512)
            goto(13,11);button(256);wait(lambda:int.from_bytes(state()[16:18],'little')>=95,40);shot('farming-food')
            button(1);wait(lambda:not value('awaitingAck'))
        wait(lambda:not value('awaitingAck'))
        saved_selected=value('selected')
        # Hold controller directions across cache boundaries to the far corner.
        for axis,mask in [('cx',128),('cy',32)]:
            print('Scrolling',axis,'to 127',flush=True);cmd(f'SET_INPUT 0 {mask} 12000');wait(lambda:value(axis)==127,90);cmd('CLEAR_INPUT 0');time.sleep(.25);wait(ready)
        assert (value('cacheX'),value('cacheY'))==(96,96)
        assert value('selected')==saved_selected
        expected=host.service.tables[0].core.world
        window=b''.join(expected[(96+y)*128+96:(96+y)*128+128] for y in range(32))
        packed=bytearray(512)
        for i,t in enumerate(window):packed[i//2]|=(7 if t==17 else 8 if t>=7 else t)<<((i&1)*4)
        actual=b''.join(bytes(cmd(f'READ_MEM SRAM {symbols["terrain"]+offset} 256')['values']) for offset in (0,256))
        assert actual==bytes(packed),'Far-corner cache differs from authoritative terrain'
        shot('large-world-corner')
        button(1024);wait(ready)
        assert (value('cx'),value('cy'))==tuple(state()[20+saved_selected*5:22+saved_selected*5])
        assert value('selected')==saved_selected
        shot('camera-selected')
        button(2048);wait(ready)
        assert (value('cx'),value('cy'))==tuple(state()[108:110])
        assert value('selected')==saved_selected
        shot('camera-home')
        # Camera travel changes no simulation state and does not move the selection.
        for axis,mask in [('cx',64),('cy',16)]:
            print('Scrolling',axis,'to 0',flush=True);cmd(f'SET_INPUT 0 {mask} 12000');wait(lambda:value(axis)==0,90);cmd('CLEAR_INPUT 0');time.sleep(.25);wait(ready)
        assert (value('cacheX'),value('cacheY'))==(0,0)
        shot('large-world-return')
        quit_game();peer.read(lambda s:s[1]==3);peer.close();peer=None
        # Host starts an online server-bot table, then closes it cleanly.
        button(128);assert value('table')==1;button(8);wait(ready);button(8);wait(lambda:state()[1]==1 and state()[11]==2);shot('server-bot-game');quit_game()
        assert not errors,errors;(out/'requests.json').write_text(json.dumps(requests));print('Actual AVR: 128x128 world, corner/return scrolling with fixed cache and preserved selection, map streaming, white cursor, shared TCP peer, movement, dropped-reply recovery without replay, typed construction, producer training/cancellation, paid training, farming, economy, routed ranged combat and kill, live Back/Quit and server bots: PASS')
        cmd('QUIT');process.wait(10)
    finally:
        if peer:peer.close()
        if api:api.close()
        if process and process.poll() is None:process.terminate();process.wait(10)
        adapter.close();listener.close();host.close()
if __name__=='__main__':run('--scroll-only' in sys.argv)
