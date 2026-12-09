#!/usr/bin/env python3
"""Production AVR console: visible local draft, deferred UART TX and exact sync."""
import argparse,json,socket,subprocess,sys,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--bundle',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
sys.path.insert(0,str(a.emulator.resolve().parent/'tools'))
from cuzebox_api import CUzeBoxApi
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
a.output.mkdir(parents=True,exist_ok=True);log=(a.output/'emulator.log').open('w')
proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--api-port',str(port)],cwd=a.output,stdout=log,stderr=log)
c=CUzeBoxApi(port=port,timeout=20)
def cmd(s):
 r=c.command(s);assert r.get('ok'),(s,r);return r
def run(n):
 cmd(f'RUN_FRAMES {n}');deadline=time.monotonic()+90
 while cmd('GET_STATE')['run_frames_remaining']:
  assert time.monotonic()<deadline;time.sleep(.05)
def press(mask):cmd(f'SET_INPUT 0 {mask} 4');run(10)
def ram():return b''.join(bytes(cmd(f'READ_MEM SRAM {n} 256')['values']) for n in range(0,4096,256))
def keyboard_geometry(elf,top,caps=False):
 symbols=subprocess.check_output(['avr-nm','-n',str(a.bundle.resolve().parent/elf)],text=True)
 start=int(next(line.split()[0] for line in symbols.splitlines() if line.endswith(' vram')),16)-0x800000
 v=ram()[start:start+86*24]
 for row,col,ch in [(0,7,'1'),(1,9,'q'),(2,10,'a'),(3,12,'z')]:
  pos=(top+row)*86+1+col;wanted=ord(ch.upper() if caps else ch)
  # A focused key may be in its intentional blink-off phase.
  assert v[pos]==wanted or (v[pos]==32 and v[pos-1]==91 and v[pos+1]==93),(row,col,ch)
 return v
def wait_text(text,frames=2400):
 for _ in range(frames//60):
  run(60)
  if text.encode() in ram():return
 raise AssertionError(text)
def events():
 s=cmd('LOGIC_TRACE STATUS');out=[]
 for seq in range(s['first_seq'],s['first_seq']+s['count'],384):out+=cmd(f'LOGIC_TRACE READ {seq} 384')['events']
 return out
try:
 c.wait_ready(15);cmd('EMU_SET resident_bootloader 1');cmd('EMU_SET resident_bootloader_file '+str(a.emulator.resolve().parent/'Bootloader.hex'));cmd('EMU_SET frame_limiter 0');cmd('EMU_SET fast_flash 1')
 cmd('LOAD_ROM WAIT '+str(a.bundle.resolve()));run(600);press(1);assert b'UNTool  [Arrows]' in ram()
 # Exercise the main-ROM field keyboard before loading the console helper.
 press(32);press(256);wait_text('Edit Text')
 keyboard_geometry('UN_TOOL.elf',11)
 cmd('SCREENSHOT '+str((a.output/'main-qwerty.png').resolve()))
 for _ in range(3):press(32)
 press(256);assert b'uzenet.usz' in ram()
 press(4);press(256);assert b'uzenet.uszZ' in ram()
 for _ in range(70):
  press(1)
  if b'UNTool  [Arrows]' in ram():break
 else:raise AssertionError('field cancellation did not return')
 for _ in range(10):press(32)
 press(256);wait_text('Line editor:')
 cmd('LOGIC_TRACE MASK 16');cmd('LOGIC_TRACE CLEAR');cmd('LOGIC_TRACE ENABLE')
 press(8);assert b'(A)add' in ram()
 keyboard_geometry('UARTCON.elf',14)
 cmd('SCREENSHOT '+str((a.output/'console-qwerty.png').resolve()))
 press(256);press(128);press(256)
 assert b'> 12' in ram();assert events()==[],events()
 cmd('SCREENSHOT '+str((a.output/'draft-12.png').resolve()))
 press(2048);assert b'> 1 ' in ram();assert events()==[]
 press(256);press(2);run(20)
 tx=events();assert [e['value'] for e in tx if e['type']=='UART_TX']==[49,50,13,10],tx
 assert b'> 12' in ram();cmd('SCREENSHOT '+str((a.output/'sent-12.png').resolve()))
 (a.output/'uart-tx.json').write_text(json.dumps(tx,indent=2)+'\n')
 cmd('LOGIC_TRACE CLEAR')
 press(64)
 for _ in range(3):press(32)
 press(256);press(1024);press(256)
 assert b'> zZ' in ram() and events()==[]
 cmd('SCREENSHOT '+str((a.output/'console-shift-qwerty.png').resolve()))
 press(2);run(20)
 assert [e['value'] for e in events() if e['type']=='UART_TX']==[122,90,13,10]
 cmd('LOGIC_TRACE MASK 4');cmd('LOGIC_TRACE CLEAR');run(4);cmd('LOGIC_TRACE DISABLE');edges=events()
 falls=[e['abs_cycle'] for e in edges if e['value']==0]
 intervals={(b-x)&0xffffffff for x,b in zip(falls,falls[1:])}
 assert len(falls)>900 and intervals=={910,1820},intervals
 (a.output/'sync-edges.json').write_text(json.dumps(edges)+'\n')
 press(1);wait_text('UNTool  [Arrows]')
 for _ in range(18):press(32)
 press(256);wait_text('UzeNet server');press(256);wait_text('UzeNet Invitation Code')
 keyboard_geometry('UARTCON.elf',11,True)
 cmd('SCREENSHOT '+str((a.output/'invite-qwerty.png').resolve()))
 press(2);wait_text('UNTool  [Arrows]')
 (a.output/'RESULT.txt').write_text('PASS: production terminal auto-probe completes; A builds visible draft with zero UART TX; delete edits locally; Y sends exactly 12 CRLF; local TX record survives with no ESP echo; console HSYNC intervals=1820/910; return works; staggered main/console/invitation QWERTY geometry and z/Z navigation verified.\n')
 print('PASS: visible AVR draft, no early TX, delete, exact submit bytes, stable sync, staggered QWERTY in both ROMs and return')
finally:
 try:cmd('QUIT')
 except Exception:pass
 c.close()
 try:proc.wait(timeout=5)
 except subprocess.TimeoutExpired:proc.terminate();proc.wait(timeout=5)
 log.close()
