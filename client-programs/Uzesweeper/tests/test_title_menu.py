#!/usr/bin/env python3
"""Exercise title choices and held-input guards through real AVR controller packets."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator',type=Path,required=True)
p.add_argument('--support',type=Path,required=True)
p.add_argument('--output',type=Path,default=ROOT/'build/title-menu')
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(a.support.resolve()))
from cuzebox_api import CUzeBoxApi
symbols={v[-1]:int(v[0],16)&65535 for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'default/uzesweeper.elf')],text=True).splitlines() if len(v:=line.split())==3}
import re
symbols.update({re.sub(r'\.lto_priv\.\d+$','',k):v for k,v in list(symbols.items())})
report={'passed':False,'rom_sha256':hashlib.sha256((ROOT/'default/uzesweeper.uze').read_bytes()).hexdigest(),'cases':[]}

class Game:
    def __init__(self,name,serial=7):
        self.folder=a.output/name;self.folder.mkdir(exist_ok=True)
        config=self.folder/'config.cfg';config.write_text(f'ResidentBootloader=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSerialRoute="{serial}"\n')
        with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        self.log=(self.folder/'emulator.log').open('w')
        self.proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(config.resolve()),'--api-port',str(port),str(ROOT/'default/uzesweeper.uze')],cwd=self.folder,stdout=self.log,stderr=self.log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
        self.api=CUzeBoxApi(port=port,timeout=15);self.api.wait_ready(20)
        self.api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        # ROM mouse hints must not choose a title row before pad tests start.
        for slot in [0,1]:self.cmd(f'PACKET_INPUT {slot} 0 16')
        self.run(320)
    def cmd(self,text):
        result=self.api.command(text);assert result.get('ok'),(text,result);return result
    def run(self,n=4):self.cmd(f'RUN_FRAMES {n}');self.api.wait_run_complete(20)
    def mem(self,name,n=1,offset=0):return bytes(self.cmd(f'READ_MEM SRAM {symbols[name]+offset} {n}')['values'])
    def byte(self,name):return self.mem(name)[0]
    def title(self):
        table=self.byte('tile_table_lo')|(self.byte('tile_table_hi')<<8)
        return bool(self.byte('flags')&32) and self.byte('Screen')==8
    def marker(self,row):return self.mem('vram',1,offset=row*32+5)[0]==9+112+ord('X')-32
    def held(self,mask,frames=4,port=0):self.cmd(f'PACKET_INPUT {port} {mask} 16');self.run(frames)
    def press(self,mask,port=0):self.held(mask,port=port);self.held(0,port=port)
    def mouse(self,port=0,left=False,right=False,dx=0,dy=0):
        axis=lambda d:abs(d)|(128 if d<0 else 0)
        motion=(axis(dy)<<8)|axis(dx)
        reverse=int(f'{motion:016b}'[::-1],2)
        packet=32768|(512 if left else 0)|(256 if right else 0)|(reverse<<16)
        self.cmd(f'PACKET_INPUT {port} {packet} 32');self.run(1)
    def position(self,x,y,port=0):
        # Packet overrides are latched at the real GPIO latch edge. A report
        # may straddle the emulator's frame boundary while foreground SD work
        # runs, so release motion and let the entire report finish before
        # checking its result. A static override otherwise repeats the delta.
        self.mouse(port);self.run(3)
        for _ in range(80):
            pos=self.mem('players',2,offset=port*19)
            if tuple(pos)==(x,y):return
            step=lambda d:(-1 if d<0 else 1)*min(24,max(1,abs(d)//2)) if d else 0
            self.mouse(port,dx=step(x-pos[0]),dy=step(y-pos[1]))
            self.mouse(port);self.run(3)
        raise AssertionError(('mouse movement',x,y,list(self.mem('players',2,offset=port*19))))
    def screenshot(self,name):
        info=self.cmd('SCREENSHOT_CAPTURE');data=bytearray()
        while len(data)<info['size']:data.extend(self.cmd(f'SCREENSHOT_READ {len(data)} 4096')['values'])
        (a.output/name).write_bytes(data);self.cmd('SCREENSHOT_CLEAR')
    def close(self):
        self.api.close();self.proc.terminate()
        try:self.proc.wait(5)
        except subprocess.TimeoutExpired:self.proc.kill();self.proc.wait()
        self.log.close()

try:
    g=Game('pad')
    try:
        assert g.title() and g.marker(12) and not g.byte('onlineActive')
        g.screenshot('title.png')
        g.press(16);assert g.marker(18) # UP wraps to LEVEL
        g.press(128);assert g.byte('skill')==2
        g.press(256);assert g.byte('skill')==3 and g.title() # A cycles CUSTOM
        g.press(64);assert g.byte('skill')==2
        g.press(16);assert g.marker(15) # UP to ONLINE
        g.held(256,60);assert g.byte('onlineActive') and not g.mem('net',1,87)[0] # No hidden face/board step
        g.press(1);g.run(400);assert g.title() and not g.byte('onlineActive')
        g.run(30);assert g.title() # Cancellation must not rejoin
        g.press(16);assert g.marker(12)
        g.held(8,160);assert not g.title() and not(g.byte('flags')&4) and g.byte('fwidth')==30
        g.held(0,8);assert not(g.byte('flags')&4)
        g.press(256);g.run(60);assert g.byte('flags')&4
        report['cases'].append('pad: wrapped selection, level cycling, direct online, cancel to title, held START guard, fresh reveal')
    finally:g.close()
    for port in [0,1]:
        g=Game(f'mouse-{port}')
        try:
            g.mouse(port);g.position(100,144,port);g.mouse(port,left=True);g.run(3);g.mouse(port);g.run(6)
            assert g.title() and g.byte('skill')==2 # Click LEVEL once
            g.position(100,120,port);g.mouse(port,left=True);g.run(3);g.mouse(port)
            for _ in range(60):
                if g.byte('onlineActive'):break
                g.run(4)
            assert g.byte('onlineActive')
            # Entry changes UART/audio ownership before its first input poll.
            # Wait for the title's held click to be observed as released.
            for _ in range(60):
                if not g.mem('players',1,port*19+10)[0]:break
                g.run(4)
            g.mouse(port,right=True);g.run(3);g.mouse(port);g.run(400);assert g.title() and not g.byte('onlineActive')
            g.position(100,96,port);g.mouse(port,left=True);g.run(40)
            assert not g.title() and not(g.byte('flags')&4)
            g.mouse(port);g.run(8);assert not(g.byte('flags')&4)
            report['cases'].append(f'mouse port {port+1}: level click, direct online click, cancel to title, local click with no accidental reveal')
        finally:g.close()
    report['passed']=True;print('PASS:',*report['cases'],sep='\n')
finally:(a.output/'result.json').write_text(json.dumps(report,indent=2)+'\n')
