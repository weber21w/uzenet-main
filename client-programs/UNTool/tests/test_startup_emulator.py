"""Full bundled startup with fragmented/delayed local AT replies and stack guard.
No hardware, WiFi credentials, live server or ESP flash writes are used.
"""
import argparse,collections,json,socket,subprocess,sys,threading,time,shutil
from pathlib import Path
p=argparse.ArgumentParser()
for name in ('emulator','bundle','elf','bootloader','output'):p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--wifi-ready',action='store_true')
p.add_argument('--ssl-socket',action='store_true')
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
card=a.output/'sd';card.mkdir();bundle=card/'UN_TOOL.UZE';shutil.copyfile(a.bundle,bundle)
sys.path.insert(0,str(a.emulator.resolve().parent/'tools'))
from cuzebox_api import CUzeBoxApi
class BufferedApi(CUzeBoxApi):
 # Trace replies are large; retain framing while avoiding one recv per byte.
 def _recv_line(self):
  pending=getattr(self,'pending',b'')
  while b'\n' not in pending:
   data=self.sock.recv(65536)
   if not data:raise RuntimeError('API connection closed')
   pending+=data
  line,self.pending=pending.split(b'\n',1)
  return line.decode('utf-8',errors='replace').strip()
 def close(self):super().close();self.pending=b''
class Peer:
 def __init__(self):
  self.server=socket.socket();self.server.bind(('127.0.0.1',0));self.server.listen();self.server.settimeout(.2)
  self.port=self.server.getsockname()[1];self.stop=False;self.commands=[];self.error=None
  self.thread=threading.Thread(target=self.serve,daemon=True);self.thread.start()
 def reply(self,line):
  self.commands.append(line.split('=',1)[0])
  if line=='AT+UZFW?':return '+UZFW:4,1\r\nOK\r\n'
  if line=='AT+UNDIAG?':return '+UNDIAG:0,3c812b1c'+'0'*40+'\r\nOK\r\n'
  if line=='AT+CIFSR':
   # UART transmission takes >15 frames, exercising startup_progress's timer.
   return '#'*256+'\r\n+CIFSR:STAIP,"'+('192.0.2.42' if a.wifi_ready else '0.0.0.0')+'"\r\n+CIFSR:STAMAC,"02:11:22:33:44:55"\r\nOK\r\n'
  if line=='AT+CWSTATE?':return '+CWSTATE:4,""\r\nOK\r\n'
  if line=='AT+CIPSTATUS':return ('STATUS:3\r\n+CIPSTATUS:0,"SSL","192.0.2.1",34567,1000,0\r\n' if a.ssl_socket else 'STATUS:2\r\n')+'OK\r\n'
  if line=='AT+CIPSEND':return 'ERROR\r\n'
  return 'OK\r\n' if line.startswith('AT') else 'ERROR\r\n'
 def serve(self):
  try:
   while not self.stop:
    try:c,_=self.server.accept()
    except socket.timeout:continue
    with c:
     c.settimeout(.2);line=bytearray()
     while not self.stop:
      try:data=c.recv(2048)
      except socket.timeout:continue
      if not data:break
      for b in data:
       if b==13 or (b==0x37 and not line):continue
       if b==10:
        if line:c.sendall(self.reply(line.decode('ascii',errors='replace')).encode())
        line.clear()
       else:
        line.append(b)
        if line.endswith(b'+++'):line.clear()
        if len(line)>512:line.clear()
  except Exception as error:
   if not self.stop:self.error=repr(error)
 def close(self):self.stop=True;self.thread.join(timeout=1);self.server.close()
peer=Peer()
with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
log=(a.output/'emulator.log').open('w')
proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--unthrottled','--paused','--api-port',str(port)],cwd=a.output,stdout=log,stderr=log)
c=BufferedApi(port=port,timeout=20)
trace=False;last=None;edges_count=0;intervals=collections.Counter();guard_base=guard_top=guard_remaining=0
result={}
def cmd(text):
 r=c.command(text);assert r.get('ok'),(text,r);return r
def mem(start,n):return bytes(cmd(f'READ_MEM SRAM {start} {n}')['values'])
def ram():return b''.join(mem(n,256) for n in range(0,4096,256))
def shot(name):cmd('SCREENSHOT '+str((a.output/(name+'.png')).resolve()))
def read_edges(frames):
 global last,edges_count
 before=edges_count
 status=cmd('LOGIC_TRACE STATUS')
 for seq in range(status['first_seq'],status['first_seq']+status['count'],384):
  for e in cmd(f'LOGIC_TRACE READ {seq} 384')['events']:
   if e['type']=='SYNC' and not e['value']:
    now=e['abs_cycle'];edges_count+=1
    if last is not None:intervals[(now-last)&0xffffffff]+=1
    last=now
 assert edges_count-before>=frames*240,("Missing SYNC pulses",frames,edges_count-before)
 assert set(intervals)<={910,1820},dict(intervals)
def run(frames):
 while frames:
  n=min(frames,4) if trace else frames
  if trace:cmd('LOGIC_TRACE CLEAR')
  cmd(f'RUN_FRAMES {n}');deadline=time.monotonic()+45
  while cmd('GET_STATE')['run_frames_remaining']:
   assert time.monotonic()<deadline,'Frame execution stopped';time.sleep(.01)
  if trace:read_edges(n)
  frames-=n
def wait(text,frames=3600):
 for _ in range(frames//30):
  if text.encode() in ram():return
  run(30)
 raise AssertionError('Screen unavailable: '+text)
# Allow menu rendering/idle AT work to finish while a normal button press
# remains held; a four-frame synthetic pulse can expire inside that work.
def press(key):cmd(f'SET_INPUT 0 {key} 12');run(60)
def guard():
 global guard_remaining
 data=b''.join(mem(n,min(256,guard_top-n)) for n in range(guard_base,guard_top,256))
 guard_remaining=next((n for n,v in enumerate(data) if v!=165),len(data))
 assert guard_remaining>=64,('Startup stack exhausted guard',guard_remaining)
try:
 c.wait_ready(15)
 cmd('EMU_SET resident_bootloader 1');cmd('EMU_SET resident_bootloader_file '+str(a.bootloader.resolve()))
 cmd('EMU_SET frame_limiter 0');cmd('EMU_SET fast_flash 1');cmd('LOAD_ROM WAIT '+str(bundle.resolve()))
 cmd('SERIAL_SET TCP_MODE 0');cmd('SERIAL_SET TCP_HOST 127.0.0.1');cmd(f'SERIAL_SET TCP_PORT {peer.port}')
 cmd('SERIAL_SET TCP_AUTORECONNECT 1');cmd('SERIAL_SET ROUTE 5')
 wait('Checking firmware',600)
 symbols=subprocess.check_output(['avr-nm','-n',str(a.elf)],text=True)
 guard_base=int(next(l.split()[0] for l in symbols.splitlines() if l.endswith(' __bss_end')),16)-0x800000
 guard_top=min(4096,cmd('READ_REGS')['sp']-96)
 assert guard_top>guard_base
 for offset in range(guard_base,guard_top,64):cmd(f'WRITE_MEM SRAM {offset} '+' '.join(['165']*min(64,guard_top-offset)))
 cmd('LOGIC_TRACE MASK 4');cmd('LOGIC_TRACE CLEAR');cmd('LOGIC_TRACE ENABLE');trace=True
 target='Setup 4/5:' if a.wifi_ready else 'Setup 3/5:'
 wait(target);run(120);guard();shot('startup-stable')
 # Idle refreshes repeat the AT/progress path without another boot.
 run(360);guard();assert target.encode() in ram()
 trace=False;cmd('LOGIC_TRACE DISABLE')
 boot=bytes(cmd('READ_MEM FLASH 61440 256')['values'])
 original=bytes(cmd('READ_MEM FLASH 0 128')['values'])
 press(1);wait('Draft:');shot('tools')
 # Return to MAIN SCREEN, repeat startup, then launch the WiFi helper.
 press(256);wait(target);guard();press(1);wait('Draft:')
 for _ in range(3):press(32)
 press(256);wait('Setup 3/5: Connect to WiFi');shot('wifi-helper')
 press(1);wait('Draft:');shot('returned-tools')
 assert bytes(cmd('READ_MEM FLASH 0 128')['values'])==original
 assert bytes(cmd('READ_MEM FLASH 61440 256')['values'])==boot
 assert not list(a.output.glob('*.esp-flash.bin')) and not peer.error
 result={'passed':True,'wifi_ready':a.wifi_ready,'startup_guard':guard_remaining,'sync_edges':edges_count,'intervals':dict(intervals),'commands':peer.commands}
 print('PASS: full startup, idle refresh, Tools/Home/WiFi round trip; stack and HSYNC guards; no ESP flash writes')
except Exception:
 result={'passed':False,'regs':cmd('READ_REGS'),'startup_guard':guard_remaining,'sync_edges':edges_count,'intervals':dict(intervals),'commands':peer.commands}
 shot('failure');raise
finally:
 (a.output/'result.json').write_text(json.dumps(result,indent=2)+'\n')
 try:cmd('QUIT')
 except Exception:pass
 c.close();peer.close()
 try:proc.wait(timeout=5)
 except subprocess.TimeoutExpired:proc.terminate();proc.wait(timeout=5)
 log.close()
