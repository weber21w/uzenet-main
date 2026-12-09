#!/usr/bin/env python3
"""Measure emitted SYNC edges in the production ROM, in menu and CRC modes."""
import argparse, collections, json, socket, subprocess, sys, time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--bundle',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
sys.path.insert(0,str(a.emulator.resolve().parent/'tools'))
from cuzebox_api import CUzeBoxApi
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
a.output.mkdir(parents=True,exist_ok=True)
log=(a.output/'sync-emulator.log').open('w')
proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--api-port',str(port)],cwd=a.output,stdout=log,stderr=log)
c=CUzeBoxApi(port=port,timeout=20)
def cmd(s):
 r=c.command(s);assert r.get('ok'),(s,r);return r
def run(n):
 cmd(f'RUN_FRAMES {n}');end=time.monotonic()+45
 while cmd('GET_STATE')['run_frames_remaining']:
  assert time.monotonic()<end;time.sleep(.05)
def press(mask):cmd(f'SET_INPUT 0 {mask} 4');run(10)
def capture(name):
 cmd('LOGIC_TRACE MASK 4');cmd('LOGIC_TRACE CLEAR');cmd('LOGIC_TRACE ENABLE');run(4);cmd('LOGIC_TRACE DISABLE')
 s=cmd('LOGIC_TRACE STATUS');events=[]
 for seq in range(s['first_seq'],s['first_seq']+s['count'],384):events+=cmd(f'LOGIC_TRACE READ {seq} 384')['events']
 (a.output/(name+'-edges.json')).write_text(json.dumps(events))
 falls=[e['abs_cycle'] for e in events if e['type']=='SYNC' and e['value']==0]
 intervals=collections.Counter((b-x)&0xffffffff for x,b in zip(falls,falls[1:]))
 widths=collections.Counter((b['abs_cycle']-x['abs_cycle'])&0xffffffff for x,b in zip(events,events[1:]) if x['value']==0 and b['value']==1)
 print(name,'fall intervals',dict(intervals),'low widths',dict(widths),flush=True)
 assert len(falls)>900,(name,len(falls))
 assert set(intervals)<={910,1820},(name,intervals)
 # Normal HSYNC and short equalization pulses must hit their exact edges.
 assert 136 in widths and 68 in widths,(name,widths)
 return {'fall_intervals':dict(intervals),'low_widths':dict(widths)}
try:
 c.wait_ready(15);cmd('EMU_SET frame_limiter 0');cmd('LOAD_ROM WAIT '+str(a.bundle.resolve()));run(100);press(1)
 result={'menu':capture('menu')}
 for _ in range(9):press(32)
 press(256);run(90);result['progress']=capture('progress')
 cmd('SCREENSHOT '+str((a.output/'sync-progress.png').resolve()))
 (a.output/'SYNC-RESULT.json').write_text(json.dumps(result,indent=2)+'\n')
 print('PASS: production menu/progress emit 1820/910-cycle sync cadence')
finally:
 try:cmd('QUIT')
 except Exception:pass
 c.close()
 try:proc.wait(timeout=5)
 except subprocess.TimeoutExpired:proc.terminate();proc.wait(timeout=5)
 log.close()
