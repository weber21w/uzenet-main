"""Actual AVR client + UART/Room substitute + real HTTP bridge/service.
Only Room authentication is substituted. Plays a full practice hand.
"""
import argparse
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
from crazy_engine import CrazyEngine,PLAYING,ROUND_OVER,MATCH_OVER
from crazy_service import GameService,handler,ThreadingHTTPServer
from crazy_adapter import CrazyAdapter

def exact(sock,n):
    result=b''
    while len(result)<n:
        data=sock.recv(n-len(result))
        if not data:raise EOFError()
        result+=data
    return result

def run(emulator):
    output=ROOT/'default/rom-test';output.mkdir(exist_ok=True)
    engine=CrazyEngine(rng=random.Random(17));service=GameService(engine)
    http=ThreadingHTTPServer(('127.0.0.1',0),handler(service))
    httpworker=threading.Thread(target=http.serve_forever,daemon=True);httpworker.start()
    adapter=CrazyAdapter(http.server_port)
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(30)
    observed=[];errors=[];drop=[False]
    def bridge():
        try:
            with listener.accept()[0] as wire:
                wire.settimeout(120)
                while True:
                    op=exact(wire,1)[0]
                    if op==0x37:wire.sendall(b'\x38')
                    elif op==0x20:assert exact(wire,8)==b'FNCRAZY1'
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
            symbols={name:int(address,16)&4095 for name,address in re.findall(r'\.(?:data|bss)\.([A-Za-z_]\w*)\s+(0x[0-9a-fA-F]+)\s+', (ROOT/'default/crazy.map').read_text())}
            def value(name):return cmd('READ_MEM SRAM %d 1'%symbols[name])['values'][0]
            def snapshot():
                addr=cmd('READ_SYMBOL state')['addr'];return bytes(cmd(f'READ_MEM SRAM {addr} 96')['values'])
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
            cmd('EMU_SET resident_bootloader 0');cmd('LOAD_ROM WAIT '+str(ROOT/'default/FN_CRAZY.UZE'))
            cmd('LOAD_SYMBOLS '+str(ROOT/'default/crazy.elf'))
            cmd('SERIAL_SET ROUTE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1')
            cmd('SERIAL_SET TCP_PORT '+str(listener.getsockname()[1]));cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET ROUTE 5')
            cmd('RESUME');time.sleep(.8);shot('table-picker')
            for _ in range(4):button(128)
            button(256);wait(lambda:value('joined')==1);settle();shot('first-turn')
            assert snapshot()[0]==PLAYING and snapshot()[2]==0
            # Draw a card but lose its reply. Refresh must not draw again.
            before=sum(r[3]==3 for r in observed);old_count=snapshot()[36]
            drop[0]=True;button(512);wait(lambda:sum(r[3]==3 for r in observed)>before)
            wait(lambda:value('error')==1,20);shot('lost-reply')
            assert sum(r[3]==3 for r in observed)==before+1
            button(8);wait(lambda:value('error')==0);settle()
            assert snapshot()[36]==old_count+1
            # Voluntary draws exercise hands beyond the original 13-card layout.
            while snapshot()[36]<16:
                assert snapshot()[7]>0
                mark=sum(r[3]==3 for r in observed);button(512)
                wait(lambda:sum(r[3]==3 for r in observed)>mark);settle()
            def navigate(index):
                n=snapshot()[36]
                for _ in range((index-value('choice'))%n):button(128)
                assert value('choice')==index
            navigate(14);shot('second-page')
            s=snapshot();eight=next((i for i in range(s[36]) if s[37+i]%13==6),None)
            assert eight is not None,'Fixture needs a wild eight'
            navigate(eight);mark=sum(r[3]==2 for r in observed);button(256)
            assert value('wildCard')==s[37+eight];shot('choose-suit')
            button(1);assert value('wildCard')==255
            assert sum(r[3]==2 for r in observed)==mark
            button(256)
            while value('suitChoice')!=2:button(128)
            button(256);wait(lambda:sum(r[3]==2 for r in observed)>mark);settle()
            played=next(r for r in observed if r[3]==2)
            assert played[7:11]==bytes([2,s[37+eight],2,0])
            for action in range(150):
                settle();s=snapshot()
                if s[0]!=PLAYING:break
                assert s[2]==0
                legal=int.from_bytes(s[89:96],'little')
                if not legal:
                    mark=len(observed);button(512)
                    wait(lambda:any(r[3] in (3,6) for r in observed[mark:]));settle();continue
                target=next(i for i in range(s[36]) if legal&(1<<i));navigate(target)
                mark=sum(r[3]==2 for r in observed);button(256)
                if value('wildCard')!=255:button(256)
                wait(lambda:sum(r[3]==2 for r in observed)>mark);settle()
            assert snapshot()[0] in (ROUND_OVER,MATCH_OVER)
            shot('round-complete');button(256);wait(lambda:snapshot()[0]==PLAYING);settle()
            assert int.from_bytes(snapshot()[5:7],'little')==2
            shot('next-round');button(4);wait(lambda:value('joined')==0);shot('left')
            assert engine.tables[4].players==[None]*4;assert not errors,errors
            print('PASS: actual AVR Crazy Eights, HTTP service, dropped-draw recovery, 16-card paging, wild suit selection/cancel, complete round, next round and leave')
            cmd('QUIT')
        finally:
            if api:api.close()
            try:process.wait(timeout=3)
            except subprocess.TimeoutExpired:process.terminate();process.wait()
            listener.close();worker.join(timeout=2);http.shutdown();http.server_close();httpworker.join(timeout=2)
            (output/'requests.json').write_text(json.dumps([list(r) for r in observed],indent=2))

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--emulator',required=True,type=Path);a=p.parse_args();run(a.emulator.resolve())
