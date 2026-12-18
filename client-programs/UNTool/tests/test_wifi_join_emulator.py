"""Run the actual AVR WiFi UI against a loopback-only AT fixture.
Exercises scan/rescan, AP selection, password entry, join and live HSYNC edges.
No physical adapter, real WiFi password or Internet server is used.
"""
import argparse
import collections
import json
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

p=argparse.ArgumentParser()
for name in ('emulator','rom','output'):
    p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--reject-join',action='store_true')
p.add_argument('--pin-bssid',action='store_true')
p.add_argument('--rescans',type=int,default=0)
p.add_argument('--dense-aps',type=int,default=0)
p.add_argument('--trace-scans',action='store_true')
p.add_argument('--stack-elf',type=Path)
p.add_argument('--empty-first',action='store_true')
p.add_argument('--ssid-unavailable',action='store_true')
p.add_argument('--extended-scan',action='store_true')
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(a.emulator.resolve().parent/'tools'))
from cuzebox_api import CUzeBoxApi

class Peer:
    def __init__(self):
        self.listener=socket.socket();self.listener.bind(('127.0.0.1',0));self.listener.listen()
        self.listener.settimeout(.2);self.port=self.listener.getsockname()[1]
        self.stop=False;self.joined=False;self.scans=0;self.joins=0;self.commands=[];self.error=None
        self.thread=threading.Thread(target=self.serve,daemon=True);self.thread.start()
    def reply(self,line):
        self.commands.append(line.split('=',1)[0])
        if line=='AT+CWLAP':
            self.scans+=1
            if a.empty_first and self.scans==1:return 'OK\r\n'
            suffix=','+'1,'*90+'0' if a.extended_scan else ''
            rows=[f'+CWLAP:(3,"Nearby AP {i:02d}",-{40+i%60},"02:aa:bb:cc:dd:{i:02x}",6)\r\n' for i in range(a.dense_aps)]
            rows.append('+CWLAP:(3,"Fixture AP",-43,"02:11:22:33:44:55",6'+suffix+')\r\n')
            return ''.join(rows)+'OK\r\n'
        if line in ('AT+CWSTATE?','AT+CWJAP_DEF?'):
            if a.ssid_unavailable:return 'ERROR\r\n'
            return '+CWSTATE:'+('2,"Fixture AP"' if self.joined else '4,""')+'\r\nOK\r\n'
        if line.startswith('AT+CWJAP='):
            self.joins+=1
            expected='AT+CWJAP="Fixture AP","11111111"'+(',"02:11:22:33:44:55"' if a.pin_bssid else '')
            if a.reject_join or line!=expected:return '+CWJAP:2\r\nERROR\r\n'
            self.joined=True;return 'WIFI CONNECTED\r\nWIFI GOT IP\r\nOK\r\n'
        if line=='AT+CIFSR':
            return '+CIFSR:STAIP,"'+('192.0.2.42' if self.joined else '0.0.0.0')+'"\r\n+CIFSR:STAMAC,"02:11:22:33:44:55"\r\nOK\r\n'
        if line=='AT+UZFW?':return '+UZFW:4,1\r\nOK\r\n'
        if line.startswith('AT+CWMODE_CUR='):return 'ERROR\r\n'
        return 'OK\r\n' if line.startswith('AT') else 'ERROR\r\n'
    def serve(self):
        try:
            while not self.stop:
                try:conn,_=self.listener.accept()
                except socket.timeout:continue
                with conn:
                    conn.settimeout(.2);line=bytearray()
                    while not self.stop:
                        try:data=conn.recv(2048)
                        except socket.timeout:continue
                        if not data:break
                        for byte in data:
                            if byte==13:continue
                            if byte==10:
                                if line:conn.sendall(self.reply(line.decode('ascii',errors='replace')).encode())
                                line.clear()
                            else:
                                line.append(byte)
                                if line.endswith(b'+++'):del line[-3:]
                                if len(line)>512:line.clear()
        except Exception as error:
            if not self.stop:self.error=repr(error)
    def close(self):
        self.stop=True;self.thread.join(timeout=1);self.listener.close()

peer=Peer()
with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
log=(a.output/'emulator.log').open('w')
process=subprocess.Popen([str(a.emulator.resolve()),'--headless','--unthrottled','--paused','--api-port',str(port)],cwd=a.output,stdout=log,stderr=log)
client=CUzeBoxApi(port=port,timeout=20)
tracing=False;last_fall=None;intervals=collections.Counter();fall_count=0
stack_base=stack_top=stack_remaining=0
def command(text):
    result=client.command(text);assert result.get('ok'),(text,result);return result
def edges():
    global last_fall,fall_count
    state=command('LOGIC_TRACE STATUS');events=[]
    for seq in range(state['first_seq'],state['first_seq']+state['count'],384):
        events+=command(f'LOGIC_TRACE READ {seq} 384')['events']
    for event in events:
        if event['type']=='SYNC' and event['value']==0:
            now=event['abs_cycle'];fall_count+=1
            if last_fall is not None:intervals[(now-last_fall)&0xffffffff]+=1
            last_fall=now
    assert set(intervals)<={910,1820},dict(intervals)
def run(frames):
    while frames:
        n=min(frames,4) if tracing else frames
        if tracing:command('LOGIC_TRACE CLEAR')
        command(f'RUN_FRAMES {n}');deadline=time.monotonic()+90
        while command('GET_STATE')['run_frames_remaining']:
            assert time.monotonic()<deadline;time.sleep(.02)
        if tracing:edges()
        frames-=n
def ram():return b''.join(bytes(command(f'READ_MEM SRAM {n} 256')['values']) for n in range(0,4096,256))
def press(mask):command(f'SET_INPUT 0 {mask} 4');run(10)
def shot(name):command('SCREENSHOT '+str((a.output/(name+'.png')).resolve()))
def wait(text,frames=1800):
    for _ in range(frames//30):
        if text.encode() in ram():return
        run(30)
    shot('failed-'+text.split()[0]);raise AssertionError(text)
try:
    client.wait_ready(15)
    command('EMU_SET frame_limiter 0')
    command('LOAD_ROM WAIT '+str(a.rom.resolve()))
    command('SERIAL_SET TCP_MODE 0');command('SERIAL_SET TCP_HOST 127.0.0.1')
    command(f'SERIAL_SET TCP_PORT {peer.port}');command('SERIAL_SET TCP_AUTORECONNECT 1');command('SERIAL_SET ROUTE 5')
    wait('Setup 3/5: Connect to WiFi');shot('wifi-start')
    if a.stack_elf:
        symbols=subprocess.check_output(['avr-nm','-n',str(a.stack_elf)],text=True)
        stack_base=int(next(line.split()[0] for line in symbols.splitlines() if line.endswith(' __bss_end')),16)-0x800000
        stack_top=min(4096,command('READ_REGS')['sp']-96)
        assert stack_top>stack_base
        for offset in range(stack_base,stack_top,64):
            command(f'WRITE_MEM SRAM {offset} '+' '.join(['165']*min(64,stack_top-offset)))
    if a.trace_scans:
        command('LOGIC_TRACE MASK 4');command('LOGIC_TRACE CLEAR');command('LOGIC_TRACE ENABLE');tracing=True
    press(256)
    if a.empty_first:
        wait('No APs.');press(256)
    wait('[Arrows] Move/page')
    def check_stack():
        global stack_remaining
        if not a.stack_elf:return
        data=b''.join(bytes(command(f'READ_MEM SRAM {n} {min(256,stack_top-n)}')['values']) for n in range(stack_base,stack_top,256))
        stack_remaining=next((n for n,v in enumerate(data) if v!=165),len(data))
        (a.output/'stack.json').write_text(json.dumps({'base':stack_base,'paint_top':stack_top,'remaining_guard':stack_remaining},indent=2)+'\n')
        assert stack_remaining>=64,('Scan stack reached static SRAM/ISR reserve',stack_remaining)
    check_stack()
    for scan in range(a.rescans):
        press(512);wait('[Arrows] Move/page')
        assert peer.scans==scan+2+int(a.empty_first)
        check_stack()
    for _ in range(a.dense_aps//18):press(128);run(20)
    for _ in range(a.dense_aps%18):press(32);run(20)
    wait('Fixture AP');shot('ap-list')
    press(2 if a.pin_bssid else 256)  # Y pins; A uses Auto, with no extra prompt.
    wait('WiFi password');assert b'Fixture AP' in ram()
    assert b'(Y) / [Enter] Done' in ram() and b'[Enter] Done   [Esc] Cancel' not in ram()
    assert b'0/64 chars' in ram()  # The SSID-select A must not type a character.
    shot('password-combined-controls')
    for _ in range(8):press(256)
    if not tracing:
        command('LOGIC_TRACE MASK 4');command('LOGIC_TRACE CLEAR');command('LOGIC_TRACE ENABLE');tracing=True
    press(2)  # Done immediately starts the connection.
    if a.reject_join:
        wait('WiFi connection failed',3600);wait('Join 2')
        assert b'Fixture AP' in ram();shot('password-rejected')
        press(256);wait('Target SSID:');assert b'Fixture AP' in ram()
        shot('target-preserved')
    else:
        wait('WiFi connected',3600);wait('192.0.2.42')
        assert b'02:11:22:33:44:55' in ram() and peer.joined and peer.joins==1
        shot('wifi-connected')
    tracing=False;command('LOGIC_TRACE DISABLE')
    assert fall_count>900 and not peer.error
    result={'passed':True,'fixture_scans':peer.scans,'fixture_join_attempts':peer.joins,'password_rejection':a.reject_join,'pin_bssid':a.pin_bssid,
        'sync_falls':fall_count,'sync_intervals':dict(intervals),'scan_trace':a.trace_scans,'scan_stack_guard':stack_remaining,'commands':peer.commands,'physical_hardware_used':False}
    (a.output/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: actual AVR scan/AP/password/join UI; '+('wrong-password error and target retained' if a.reject_join else 'SSID/IP/MAC verified')+'; continuous 1820/910-cycle sync')
except Exception:
    (a.output/'failure.json').write_text(json.dumps({'regs':command('READ_REGS'),'sync_falls':fall_count,'intervals':dict(intervals),'scans':peer.scans},indent=2)+'\n')
    shot('failure')
    raise
finally:
    (a.output/'fixture.json').write_text(json.dumps({'scans':peer.scans,'joins':peer.joins,'joined':peer.joined,'commands':peer.commands,'error':peer.error},indent=2)+'\n')
    try:command('QUIT')
    except Exception:pass
    client.close();peer.close()
    try:process.wait(timeout=5)
    except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
    log.close()
