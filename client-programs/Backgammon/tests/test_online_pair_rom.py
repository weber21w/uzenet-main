"""Two actual AVR clients, separate authenticated-UID substitutes, one table."""
import copy
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import threading
import time
from test_online_rom import ROOT,exact
from backgammon_engine import BackgammonAdapter,ROLL,MOVE
from http_game_fixture import HTTPGame

def run(emulator):
    dice=iter([6,1]*1000); server=BackgammonAdapter(die=lambda:next(dice)); lock=threading.Lock()
    game=HTTPGame(server)
    observed=[]; errors=[]; sessions=[]
    class Client:
        def __init__(self,index):
            self.index=index; self.uid=900+index
            self.history=[]
            self.output=ROOT/'default'/'online-pair-test'/str(index); self.output.mkdir(parents=True,exist_ok=True)
            self.listener=socket.socket(); self.listener.bind(('127.0.0.1',0)); self.listener.listen(); self.listener.settimeout(20)
            port=self.listener.getsockname()[1]
            def bridge():
                try:
                    with self.listener.accept()[0] as wire:
                        wire.settimeout(60)
                        while True:
                            op=exact(wire,1)[0]
                            if op==0x37:wire.sendall(b'\x38')
                            elif op==0x20:assert exact(wire,8)==b'FNBACKGM'
                            elif op==0x26:exact(wire,2)
                            elif op==0x35:exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                            elif op==0xf8:
                                request=exact(wire,exact(wire,1)[0])
                                with lock:
                                    observed.append((self.uid,request)); replies=game.bridge.handle(self.uid,request)
                                assert replies and not replies[0][3],(self.uid,list(request))
                                for reply in replies:wire.sendall(bytes([0xf8,len(reply)])+reply)
                            else:raise AssertionError(op)
                except EOFError:pass
                except Exception as e:errors.append(repr(e))
            self.worker=threading.Thread(target=bridge,daemon=True);self.worker.start()
            with socket.socket() as reserve:reserve.bind(('127.0.0.1',0));apiport=reserve.getsockname()[1]
            self.log=(self.output/'emulator.log').open('w')
            self.process=subprocess.Popen([str(emulator),'--headless','--paused','--api-port',str(apiport)],cwd=self.output,stdout=self.log,stderr=self.log,
                env={**os.environ,'APPDATA':str(self.output),'LOCALAPPDATA':str(self.output)},creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
            sessions.append(self)
            for _ in range(100):
                try:self.api=socket.create_connection(('127.0.0.1',apiport),timeout=.5);break
                except OSError:assert self.process.poll() is None;time.sleep(.1)
            self.api.settimeout(10);self.stream=self.api.makefile('rwb',buffering=0);self.stream.readline()
            self.cmd('EMU_SET resident_bootloader 0');self.cmd('LOAD_ROM WAIT '+str(ROOT/'default/FNBACKGM.UZE'))
            self.cmd('LOAD_SYMBOLS '+str(ROOT/'default/Backgammon.elf'))
            self.cmd('SERIAL_SET ROUTE 0');self.cmd('SERIAL_SET TCP_HOST 127.0.0.1');self.cmd(f'SERIAL_SET TCP_PORT {port}')
            self.cmd('SERIAL_SET TCP_MODE 0');self.cmd('SERIAL_SET ROUTE 5');self.cmd('RESUME');time.sleep(.5)
        def cmd(self,text):
            self.stream.write((text+'\n').encode());result=json.loads(self.stream.readline());assert result.get('ok')==1,(text,result);return result
        def button(self,mask):
            self.cmd(f'SET_INPUT 0 {mask} 8');time.sleep(.22);self.cmd('CLEAR_INPUT 0');time.sleep(.18)
            self.history.append({'button':mask,**{n:self.value(n) for n in ('cursor','selected','phase','undoCount')}})
        def value(self,name):return self.cmd('READ_SYMBOL '+name)['value']
        def wait(self,op,start=0):
            until=time.monotonic()+12
            while not any(uid==self.uid and r[3]==op for uid,r in observed[start:]):
                assert not errors,errors;assert time.monotonic()<until,(self.uid,op);time.sleep(.1)
            time.sleep(.4)
        def join(self):
            self.button(32);self.button(256);self.button(256);self.wait(1)
        def slot(self,p,color):return (26 if color else 12) if p==25 else (13 if color else 27) if p==0 else p-13 if p>=13 else 26-p
        def navigate(self,dest):
            current=self.value('cursor')
            if current//14!=dest//14:self.button(16)
            distance=(dest%14-current%14)%14
            for _ in range(min(distance,14-distance)):self.button(128 if distance<=7 else 64)
            assert self.value('cursor')==dest,(current,dest,self.value('cursor'),self.history[-8:])
        def turn(self):
            table=server.tables[0]
            if table.phase==ROLL:
                mark=len(observed);self.button(256);self.wait(2,mark)
            trial=copy.deepcopy(table);color=trial.turn;plan=[]
            while trial.legal():
                m=trial.legal()[0];plan.extend(m[:3])
                self.navigate(self.slot(m[0],color));self.button(256);assert self.value('selected')==m[0]
                self.navigate(self.slot(m[1],color));self.button(256)
                until=time.monotonic()+10
                while self.value('selected')!=255:
                    assert time.monotonic()<until,('Move did not complete',m,self.history[-5:])
                    time.sleep(.05)
                assert self.value('undoCount')==len(plan)//3
                trial.apply(m)
            assert self.value('phase') in (2,4)
            self.cmd('SCREENSHOT '+str(self.output/('review-%d.bmp'%len(observed))))
            mark=len(observed);self.button(256);self.wait(3,mark)
            r=next(r for uid,r in observed[mark:] if uid==self.uid and r[3]==3)
            assert r[7]==len(plan)//3 and list(r[8:8+len(plan)])==plan
        def leave(self):
            self.button(8)
            for _ in range(4):self.button(32)
            mark=len(observed);self.button(256);self.wait(5,mark)
    try:
        blue=Client(0);blue.join();assert server.tables[0].phase==0
        white=Client(1);white.join();time.sleep(2)
        assert server.tables[0].turn==0
        blue.turn();time.sleep(2);assert server.tables[0].turn==1
        white.turn();time.sleep(2);assert server.tables[0].turn==0 and server.tables[0].board[0][25]==1
        blue.turn();time.sleep(2);assert server.tables[0].turn==1 and server.tables[0].board[1][25]==1
        blue.leave();white.leave();assert server.tables[0].players==[None,None]
        assert not errors,errors
        print('PASS: two AVR clients, separate UIDs, human join/wait, Blue and White turns, remote hit, bar re-entry and leave')
    finally:
        for client in sessions:
            try:client.cmd('QUIT')
            except Exception:pass
            try:client.process.wait(timeout=3)
            except subprocess.TimeoutExpired:client.process.terminate();client.process.wait()
            client.api.close();client.listener.close();client.worker.join(timeout=1);client.log.close()
            (client.output/'input-trace.json').write_text(json.dumps(client.history,indent=2))
        game.close()

if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser();p.add_argument('--emulator',required=True,type=Path);a=p.parse_args();run(a.emulator.resolve())
