"""Actual AVR client + UART/Room substitute + real HTTP bridge/service.
Only Room authentication is substituted. Plays a full practice hand.
"""
import argparse
import json
import os
from pathlib import Path
import random
import socket
import subprocess
import sys
import threading
import time
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'server'))
from hearts_engine import HeartsEngine,PASSING,PLAYING,HAND_OVER
from hearts_service import GameService,handler,ThreadingHTTPServer
from hearts_adapter import HeartsAdapter

def exact(sock,n):
    result=b''
    while len(result)<n:
        data=sock.recv(n-len(result))
        if not data:raise EOFError()
        result+=data
    return result

def run(emulator):
    output=ROOT/'default/rom-test';output.mkdir(exist_ok=True)
    engine=HeartsEngine(rng=random.Random(17));service=GameService(engine)
    http=ThreadingHTTPServer(('127.0.0.1',0),handler(service))
    httpworker=threading.Thread(target=http.serve_forever,daemon=True);httpworker.start()
    adapter=HeartsAdapter(http.server_port)
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(30)
    observed=[];errors=[];drop=[False]
    def bridge():
        try:
            with listener.accept()[0] as wire:
                wire.settimeout(120)
                while True:
                    op=exact(wire,1)[0]
                    if op==0x37:wire.sendall(b'\x38')
                    elif op==0x20:assert exact(wire,8)==b'FNHEART1'
                    elif op==0x26:exact(wire,2)
                    elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                    elif op==0xf8:
                        request=exact(wire,exact(wire,1)[0]);observed.append(request)
                        replies=adapter.handle(900,request)
                        assert replies and replies[0][3]==0,(list(request),[list(r) for r in replies])
                        if drop[0] and request[3]==3:drop[0]=False;continue
                        for reply in replies:wire.sendall(bytes([248,len(reply)])+reply)
                    else:raise AssertionError('Unexpected UART byte: '+str(op))
        except EOFError:pass
        except Exception as e:errors.append(repr(e))
    worker=threading.Thread(target=bridge,daemon=True);worker.start()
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
            def value(name):return cmd('READ_SYMBOL '+name)['value']
            def snapshot():
                addr=cmd('READ_SYMBOL state')['addr'];return bytes(cmd(f'READ_MEM SRAM {addr} 68')['values'])
            def button(mask):
                cmd(f'SET_INPUT 0 {mask} 8');time.sleep(.22);cmd('CLEAR_INPUT 0');time.sleep(.18)
            def wait(predicate,timeout=15):
                end=time.monotonic()+timeout
                while not predicate():
                    assert not errors,errors
                    assert time.monotonic()<end,('Timed out',list(snapshot()),errors)
                    time.sleep(.08)
            def settle():wait(lambda:not value('busy') and not value('pending'))
            def shot(name):cmd('SCREENSHOT '+str(output/(name+'.bmp')))
            cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_HEART.UZE'))
            cmd('LOAD_SYMBOLS '+str(ROOT/'default/hearts.elf'))
            cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1')
            cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5')
            cmd('RESUME');time.sleep(.8);shot('table-picker')
            for _ in range(4):button(128)
            button(256);wait(lambda:value('joined')==1);settle();shot('passing')
            assert snapshot()[0]==PASSING
            # Pick, unpick, clear, and submit exactly three cards.
            button(256);assert value('pickCount')==1
            button(256);assert value('pickCount')==0
            for i in range(3):button(256);button(128)
            assert value('pickCount')==3
            button(1);assert value('pickCount')==0
            for i in range(3):button(256);button(128)
            button(512);wait(lambda:snapshot()[0]==PLAYING);settle();shot('first-turn')
            plays=0;lost=False
            while snapshot()[0]==PLAYING:
                settle();s=snapshot();assert s[1]==0 and s[2]==0
                legal=int.from_bytes(s[62:64],'little');assert legal
                target=next(i for i in range(s[48]) if legal&(1<<i))
                # The client also blocks illegal cards before sending them.
                bad=next((i for i in range(s[48]) if not legal&(1<<i)),None)
                def navigate(index):
                    for _ in range((index-value('choice'))%s[48]):button(128)
                    assert value('choice')==index
                if plays==0 and bad is not None:
                    navigate(bad);mark=len(observed);button(256)
                    assert not any(r[3]==3 for r in observed[mark:])
                navigate(target)
                if not lost:drop[0]=True;lost=True
                before=sum(r[3]==3 for r in observed);button(256)
                wait(lambda:sum(r[3]==3 for r in observed)>before)
                if plays==0:
                    wait(lambda:value('error')==1,20);shot('lost-reply')
                    assert sum(r[3]==3 for r in observed)==before+1
                    button(8);wait(lambda:value('error')==0);settle()
                else:settle()
                plays+=1
            assert snapshot()[0]==HAND_OVER and plays==13
            assert sum(engine.tables[4].penalties)==26
            shot('hand-complete');button(256);wait(lambda:snapshot()[0]==PASSING);settle()
            assert snapshot()[3]==1 and int.from_bytes(snapshot()[5:7],'little')==2
            shot('next-hand');button(4);wait(lambda:value('joined')==0);shot('left')
            assert engine.tables[4].players==[None]*4;assert not errors,errors
            print('PASS: actual AVR Hearts, HTTP service, pass selection, illegal-card guard, 13-card hand, dropped-reply recovery, next-hand passing and leave')
            cmd('QUIT')
        finally:
            if api:api.close()
            try:process.wait(timeout=3)
            except subprocess.TimeoutExpired:process.terminate();process.wait()
            listener.close();worker.join(timeout=2);http.shutdown();http.server_close();httpworker.join(timeout=2)
            (output/'requests.json').write_text(json.dumps([list(r) for r in observed],indent=2))

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--emulator',required=True,type=Path);a=p.parse_args();run(a.emulator.resolve())
