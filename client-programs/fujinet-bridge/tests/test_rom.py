"""Actual AVR Bridge client with three scripted direct-HTTP human substitutes.
No bot strategy is part of the game. Room authentication alone is substituted.
"""
import argparse
from http.client import HTTPConnection
import json
import os
from pathlib import Path
import random
import re
import socket
import subprocess
import sys
import threading
import time
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'server'))
from bridge_engine import BridgeEngine,AUCTION,PLAYING,DEAL_OVER
from bridge_service import GameService,handler,ThreadingHTTPServer
from bridge_adapter import BridgeAdapter

def exact(sock,n):
    result=b''
    while len(result)<n:
        data=sock.recv(n-len(result))
        if not data:raise EOFError()
        result+=data
    return result

def run(emulator):
    output=ROOT/'default/rom-test';output.mkdir(exist_ok=True)
    engine=BridgeEngine(rng=random.Random(17));service=GameService(engine)
    http=ThreadingHTTPServer(('127.0.0.1',0),handler(service))
    httpworker=threading.Thread(target=http.serve_forever,daemon=True);httpworker.start()
    adapter=BridgeAdapter(http.server_port)
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(30)
    observed=[];errors=[];drop=[False];stop=threading.Event();joinPeers=threading.Event();readyPeers=threading.Event()
    def bridge():
        try:
            with listener.accept()[0] as wire:
                wire.settimeout(180)
                while True:
                    op=exact(wire,1)[0]
                    if op==0x37:wire.sendall(b'\x38')
                    elif op==0x20:assert exact(wire,8)==b'FNBRIDG1'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==0xf8:
                        request=exact(wire,exact(wire,1)[0]);observed.append(request)
                        replies=adapter.handle(900,request)
                        assert replies and replies[0][3]==0,(list(request),[list(r) for r in replies])
                        if drop[0] and request[3]==3:drop[0]=False;continue
                        for reply in replies:wire.sendall(bytes([248,len(reply)])+reply)
                    else:raise AssertionError('Unexpected UART byte '+str(op))
        except EOFError:pass
        except Exception as e:errors.append(repr(e))
    worker=threading.Thread(target=bridge,daemon=True);worker.start()
    def get(path):
        c=HTTPConnection('127.0.0.1',http.server_port,timeout=5)
        try:c.request('GET',path);r=c.getresponse();assert r.status==200;return r.read()
        finally:c.close()
    tokens=[get('/session').decode() for _ in range(3)];seq=[0]*3;states=[None]*3;lastpoll=[0]*3
    def peer_call(index,op=1,arg=None):
        time.sleep(.25);seq[index]=(seq[index]+1)%256
        revision=int.from_bytes(states[index][9:11],'little') if states[index] else 0
        wire=bytes([12,seq[index],0,op,0,revision&255,revision>>8,0 if arg is None else 1,arg or 0,0,0,0])
        reply=get('/request?session='+tokens[index]+'&data='+wire.hex())
        assert reply[:4]==bytes([12,seq[index],0,0]),list(reply[:8])
        if reply[8:]:states[index]=reply[8:]
        lastpoll[index]=time.monotonic();return states[index]
    def peers():
        try:
            while not joinPeers.wait(.1):
                if stop.is_set():return
            for p in range(3):peer_call(p)
            while not stop.wait(.05):
                for p in range(3):
                    if time.monotonic()-lastpoll[p]>20:peer_call(p)
                with service.lock:phase=engine.tables[0].phase;actor=engine.tables[0].actor()
                if phase in (AUCTION,PLAYING) and actor in (1,2,3):
                    p=actor-1;s=peer_call(p)
                    if s[3]!=actor:continue
                    if phase==AUCTION:peer_call(p,2,0)
                    else:
                        dummy=s[2]==s[12];base=79 if dummy else 65
                        mask=int.from_bytes(s[94:96] if dummy else s[92:94],'little')
                        assert mask
                        i=next(i for i in range(13) if mask&(1<<i));peer_call(p,3,s[base+i])
                elif phase==DEAL_OVER and readyPeers.is_set():
                    for p in range(3):
                        s=peer_call(p)
                        if s[0]==DEAL_OVER and not s[14]&(1<<(p+1)):peer_call(p,4)
        except Exception as e:errors.append(repr(e))
    peerworker=threading.Thread(target=peers,daemon=True);peerworker.start()
    with socket.socket() as reserve:reserve.bind(('127.0.0.1',0));apiport=reserve.getsockname()[1]
    with (output/'emulator.log').open('w') as log:
        process=subprocess.Popen([str(emulator),'--headless','--paused','--api-port',str(apiport)],cwd=output,
            env={**os.environ,'APPDATA':str(output),'LOCALAPPDATA':str(output)},stdout=log,stderr=log,
            creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        api=None
        try:
            for _ in range(100):
                try:api=socket.create_connection(('127.0.0.1',apiport),timeout=.5);break
                except OSError:assert process.poll() is None;time.sleep(.1)
            assert api;api.settimeout(10);stream=api.makefile('rwb',buffering=0);stream.readline()
            def cmd(text):
                stream.write((text+'\n').encode());reply=json.loads(stream.readline());assert reply.get('ok')==1,(text,reply);return reply
            symbols={name:int(address,16)&4095 for name,address in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+', (ROOT/'default/bridge.map').read_text())}
            def value(name):return cmd('READ_MEM SRAM %d 1'%symbols[name])['values'][0]
            def snapshot():return bytes(cmd('READ_MEM SRAM %d 144'%symbols['state'])['values'])
            def button(mask):cmd(f'SET_INPUT 0 {mask} 8');time.sleep(.22);cmd('CLEAR_INPUT 0');time.sleep(.18)
            def wait(predicate,timeout=20):
                end=time.monotonic()+timeout
                while not predicate():
                    assert not errors,errors
                    assert time.monotonic()<end,('Timed out',list(snapshot()),errors)
                    time.sleep(.08)
            def settle():wait(lambda:not value('busy') and not value('pending'))
            def shot(name):cmd('SCREENSHOT '+str(output/(name+'.bmp')))
            cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_BRIDG.UZE'))
            cmd('LOAD_SYMBOLS '+str(ROOT/'default/bridge.elf'))
            cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1')
            cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5')
            cmd('RESUME');time.sleep(.8);shot('table-picker');button(256)
            wait(lambda:value('joined')==1);settle();joinPeers.set();wait(lambda:snapshot()[0]==AUCTION);settle()
            assert snapshot()[1:6]==bytes([0,0,0,0,1]);assert snapshot()[78:92]==bytes([0])+bytes([255]*13)
            shot('auction');button(2);settle();shot('auction-history');button(2);settle()
            for _ in range(5):button(128)
            assert value('bidChoice')==5;button(256)
            wait(lambda:snapshot()[0]==PLAYING and snapshot()[3]==0 and snapshot()[13]==1);settle();shot('dummy-exposed')
            assert (snapshot()[11],snapshot()[12])==(0,2)
            own_plays=0;dummy_plays=0
            for action in range(26):
                wait(lambda:snapshot()[0]==DEAL_OVER or (snapshot()[3]==0 and not value('busy') and not value('pending')))
                s=snapshot();assert s[0]==PLAYING
                dummy=s[2]==s[12];n=s[78 if dummy else 64]
                legal=int.from_bytes(s[94:96] if dummy else s[92:94],'little');assert legal
                target=next(i for i in range(n) if legal&(1<<i))
                for _ in range((target-value('choice'))%n):button(128)
                assert value('choice')==target
                if dummy:dummy_plays+=1
                else:own_plays+=1
                if action==0:drop[0]=True
                mark=sum(r[3]==3 for r in observed);button(256);wait(lambda:sum(r[3]==3 for r in observed)>mark)
                if action==0:
                    wait(lambda:value('error')==1,20);shot('lost-reply')
                    assert sum(r[3]==3 for r in observed)==mark+1
                    button(8);wait(lambda:value('error')==0)
                settle()
            wait(lambda:snapshot()[0]==DEAL_OVER);settle();shot('score-breakdown')
            assert (own_plays,dummy_plays)==(13,13)
            assert sum(snapshot()[16:18])==13
            readyPeers.set();button(256);wait(lambda:snapshot()[0]==AUCTION and snapshot()[5]==2);settle()
            assert snapshot()[6]==1;shot('next-deal');stop.set();peerworker.join(timeout=5)
            button(4);wait(lambda:value('joined')==0);shot('left');assert not errors,errors
            print('PASS: actual AVR Bridge, three direct HTTP peers, auction, dummy privacy/control, own and dummy 26 cards, lost-play recovery, scoring, next-deal vulnerability and leave')
            cmd('QUIT')
        finally:
            stop.set();peerworker.join(timeout=5)
            for p in range(3):
                try:peer_call(p,5)
                except Exception:pass
            if api:api.close()
            try:process.wait(timeout=3)
            except subprocess.TimeoutExpired:process.terminate();process.wait()
            listener.close();worker.join(timeout=2);http.shutdown();http.server_close();httpworker.join(timeout=2)
            (output/'requests.json').write_text(json.dumps([list(r) for r in observed],indent=2))

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--emulator',required=True,type=Path);a=p.parse_args();run(a.emulator.resolve())
