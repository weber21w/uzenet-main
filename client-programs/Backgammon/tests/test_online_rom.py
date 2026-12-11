"""Drive the actual AVR ROM through a local Room/UART bridge.
Only authentication is substituted; protocol, rules, UART, graphics, controls,
undo, turn submission, cube and reconnection use the real implementation.
"""
import argparse
import copy
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import threading
import time
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from backgammon_engine import BackgammonAdapter, ROLL, MOVE, WON
from http_game_fixture import HTTPGame

ROOT=Path(__file__).resolve().parents[1]

def exact(wire,n):
    result=b''
    while len(result)<n:
        data=wire.recv(n-len(result))
        if not data: raise EOFError()
        result+=data
    return result

def run(emulator):
    output=ROOT/'default'/'online-test'; output.mkdir(exist_ok=True)
    listener=socket.socket(); listener.bind(('127.0.0.1',0)); listener.listen(); listener.settimeout(30)
    port=listener.getsockname()[1]
    dice=iter([6,1]*1000)
    adapter=BackgammonAdapter(die=lambda:next(dice)); observed=[]; failures=[]; drop=[None]; trace=[]
    game=HTTPGame(adapter)
    def bridge():
        try:
            with listener.accept()[0] as wire:
                wire.settimeout(60)
                while True:
                    op=exact(wire,1)[0]
                    if op==0x37: wire.sendall(b'\x38')
                    elif op==0x20: assert exact(wire,8)==b'FNBACKGM'
                    elif op==0x26: exact(wire,2)
                    elif op==0x35: exact(wire,1); wire.sendall(b'\x36'+bytes(9))
                    elif op==0xf8:
                        request=exact(wire,exact(wire,1)[0]); observed.append(request)
                        replies=game.bridge.handle(1234,request)
                        assert replies and replies[0][3]==0,(list(request),[list(r) for r in replies])
                        if request[3]==drop[0]: drop[0]=None; continue
                        for reply in replies: wire.sendall(bytes([0xf8,len(reply)])+reply)
                    else: raise AssertionError('Unexpected UART byte %02x'%op)
        except EOFError: pass
        except Exception as e: failures.append(repr(e))
    worker=threading.Thread(target=bridge,daemon=True); worker.start()
    with socket.socket() as reserve: reserve.bind(('127.0.0.1',0)); apiport=reserve.getsockname()[1]
    with (output/'emulator.log').open('w') as log:
        private=output/'appdata'; private.mkdir(exist_ok=True)
        process=subprocess.Popen([str(emulator),'--headless','--paused','--api-port',str(apiport)],cwd=output,stdout=log,stderr=log,
                                 env={**os.environ,'APPDATA':str(private),'LOCALAPPDATA':str(private)},
                                 creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        api=None
        try:
            for _ in range(150):
                try: api=socket.create_connection(('127.0.0.1',apiport),timeout=.5); break
                except OSError:
                    assert process.poll() is None, 'Emulator exited; see emulator.log'
                    time.sleep(.1)
            assert api,'No emulator API'; api.settimeout(10)
            stream=api.makefile('rwb',buffering=0); stream.readline()
            def command(text):
                stream.write((text+'\n').encode()); reply=json.loads(stream.readline())
                assert reply.get('ok')==1,(text,reply)
                return reply
            def button(mask):
                command(f'SET_INPUT 0 {mask} 8'); time.sleep(.22); command('CLEAR_INPUT 0'); time.sleep(.18)
                values={name:command('READ_SYMBOL '+name) for name in ('cursor','selected','phase','undoCount')}
                addr=command('READ_SYMBOL bgNet')['addr']
                trace.append({'button':mask,**values,'net':command(f'READ_MEM SRAM {addr} 13')})
            def wait_op(op,since=0,timeout=12):
                until=time.monotonic()+timeout
                while not any(r[3]==op for r in observed[since:]):
                    assert not failures,failures
                    assert time.monotonic()<until,(op,[list(r) for r in observed])
                    time.sleep(.1)
                time.sleep(.35)
            def shot(name): command('SCREENSHOT '+str(output/(name+'.bmp')))
            def slot(point): return 12 if point==25 else 27 if point==0 else point-13 if point>=13 else 26-point
            def do_move(m):
                start=slot(m[0]); end=slot(m[1])
                def navigate(dest):
                    current=command('READ_SYMBOL cursor')['value']
                    if current//14!=dest//14:button(16)
                    delta=(dest%14-current%14)%14
                    for _ in range(min(delta,14-delta)):button(128 if delta<=7 else 64)
                    assert command('READ_SYMBOL cursor')['value']==dest
                navigate(start)
                button(256)
                assert command('READ_SYMBOL selected')['value']==m[0]
                navigate(end);button(256)
                until=time.monotonic()+10
                while command('READ_SYMBOL selected')['value']!=255:
                    assert time.monotonic()<until,('Move did not complete',m)
                    time.sleep(.05)
            command('EMU_SET resident_bootloader 0')
            command('LOAD_ROM WAIT '+str(ROOT/'default'/'FNBACKGM.UZE'))
            command('LOAD_SYMBOLS '+str(ROOT/'default'/'Backgammon.elf'))
            command('SERIAL_SET ROUTE 0'); command('SERIAL_SET TCP_HOST 127.0.0.1')
            command(f'SERIAL_SET TCP_PORT {port}'); command('SERIAL_SET TCP_MODE 0'); command('SERIAL_SET ROUTE 5')
            command('RESUME'); time.sleep(1); shot('title')
            button(32); button(256); time.sleep(.3)
            for _ in range(8): button(128)
            shot('table-picker'); button(256); wait_op(1); time.sleep(.5); shot('online-board')
            table=adapter.tables[8]; assert table.phase==MOVE and table.turn==0
            # Exercise local undo before sending any moves to the server.
            trial=copy.deepcopy(table); first=trial.legal()[0]
            do_move(first); button(2); time.sleep(.3)
            assert not any(r[3]==3 for r in observed)
            trial=copy.deepcopy(table); expected=[]
            while trial.legal():
                m=trial.legal()[0]; do_move(m); expected.extend(m[:3]); trial.apply(m)
            shot('review-turn'); before=len(observed); button(256); wait_op(3,before)
            request=next(r for r in observed[before:] if r[3]==3)
            assert request[7]==len(expected)//3 and list(request[8:8+len(expected)])==expected,(list(request),expected)
            shot('after-turn'); assert table.turn==0 and table.phase==ROLL
            # Offer a cube; the practice bot accepts or drops under server rules.
            before=len(observed); button(512); wait_op(4,before)
            if table.phase==WON:
                before=len(observed); button(256); wait_op(8,before)
                trial=copy.deepcopy(table)
                while trial.legal():
                    m=trial.legal()[0]; do_move(m); trial.apply(m)
                before=len(observed); button(256); wait_op(3,before)
            assert table.phase==ROLL and table.turn==0
            # Lose a roll reply after the server has acted. The client must
            # refresh state instead of rerolling or repeating the command.
            drop[0]=2; before=len(observed); button(256); wait_op(2,before)
            rolled=table.dice[:]
            until=time.monotonic()+15
            while True:
                addr=command('READ_SYMBOL bgNet')['addr']
                if command(f'READ_MEM SRAM {addr} 13')['values'][6]: break
                assert time.monotonic()<until,'Client did not time out the missing reply'
                time.sleep(.1)
            time.sleep(.3); shot('network-error')
            before_retry=len(observed); button(256); wait_op(1,before_retry)
            assert table.dice==rolled and sum(r[3]==2 for r in observed[before:])==1
            shot('recovered')
            button(8)
            for _ in range(4):button(32)
            before=len(observed); button(256); wait_op(5,before); time.sleep(.5)
            assert adapter.tables[8].players==[None,None]
            shot('left-table'); assert not failures,failures
            print('PASS: actual AVR ROM, saved-link bootstrap, UART, practice join, local undo, atomic turn, cube, lost-reply recovery, leave')
            command('QUIT')
        finally:
            if api: api.close()
            try: process.wait(timeout=3)
            except subprocess.TimeoutExpired: process.terminate(); process.wait()
            listener.close(); worker.join(timeout=2)
            game.close()
            (output/'requests.json').write_text(json.dumps([list(r) for r in observed],indent=2))
            (output/'input-trace.json').write_text(json.dumps(trace,indent=2))

if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--emulator',required=True,type=Path); args=parser.parse_args(); run(args.emulator.resolve())
