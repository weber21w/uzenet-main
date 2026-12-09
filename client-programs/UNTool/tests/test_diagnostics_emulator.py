#!/usr/bin/env python3
"""Isolated emulator regression: startup trace handoff, scrolling, report save and return.
Requires the native CUzeboxEX API and a Bootloader 5.0.6+ HEX. No live ESP or
server is contacted. Supply the self-contained UN_TOOL.UZE release.
"""
import argparse,json,os,socket,subprocess,sys,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--api-tools',type=Path,required=True);p.add_argument('--bootloader',type=Path,required=True);p.add_argument('--bundle',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
sys.path.insert(0,str(a.api_tools));from cuzebox_api import CUzeBoxApi
a.output.mkdir(parents=True,exist_ok=True)
with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
log=(a.output/'emulator.log').open('w')
process=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--api-port',str(port)],cwd=a.output,stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
client=CUzeBoxApi(port=port,timeout=20)
def command(text):
 result=client.command(text);assert result.get('ok'),(text,result);return result
def run(frames):
 command(f'RUN_FRAMES {frames}');deadline=time.monotonic()+90
 while command('GET_STATE')['run_frames_remaining']:
  assert time.monotonic()<deadline,'frame run timed out';time.sleep(.1)
def press(mask):command(f'SET_INPUT 0 {mask} 4');run(10)
def memory(region,address,count):return bytes(command(f'READ_MEM {region} {address} {count}')['values'])
def screen_contains(text):
 ram=b''.join(memory('SRAM',n,256) for n in range(0,4096,256));assert text.encode() in ram,text
def shot(name):command('SCREENSHOT '+str((a.output/(name+'.png')).resolve()))

try:
 client.wait_ready(15)
 command('EMU_SET resident_bootloader 1');command('EMU_SET resident_bootloader_file '+str(a.bootloader.resolve()));command('EMU_SET frame_limiter 0');command('EMU_SET fast_flash 1')
 command('LOAD_ROM WAIT '+str(a.bundle.resolve()));run(600)
 for _ in range(80):
  press(1)
  try:screen_contains('Draft:');break
  except AssertionError:run(60)
 else:raise AssertionError('startup did not reach Tools')
 original=memory('FLASH',0,128)
 header=memory('SPIRAM',65536+0xd400,12)
 assert header[:5]==b'UZDG\x02'
 count=int.from_bytes(header[8:10],'little');assert count>0
 screen_contains('1 of 22')
 for _ in range(21):press(32)
 screen_contains('> Startup diagnostics');screen_contains('22 of 22');shot('diagnostics-menu')
 press(256)
 for _ in range(60):
  run(60)
  try:screen_contains('[Up/Down] Scroll');break
  except AssertionError:pass
 else:raise AssertionError('diagnostics helper did not launch')
 run(60);screen_contains('records; Vsync');shot('trace-view')
 assert memory('SPIRAM',65536+0xd400,12)==header
 press(32);run(30);shot('trace-scrolled')
 press(512)
 for _ in range(80):
  run(60)
  try:screen_contains('Saved UN_DIAG.TXT on SD');break
  except AssertionError:pass
 else:raise AssertionError('diagnostic export failed')
 shot('report-saved')
 data=(a.bundle.parent/'UN_DIAG.TXT').read_bytes()
 assert len(data)==32768 and b'Tool 1.1 build 2026110401' in data and b'AT ' in data
 (a.output/'exported-UN_DIAG.TXT').write_bytes(data)
 press(256);run(60);press(1)
 for _ in range(60):
  run(60)
  try:screen_contains('Draft:');break
  except AssertionError:pass
 else:raise AssertionError('diagnostics helper did not return')
 assert memory('FLASH',0,128)==original
 assert memory('SPIRAM',65536+0xd400,12)==header
 shot('returned-main-tools')
 result='PASS: actual startup trace survives diagnostic ROM handoff; scroll, SD text export/readback, return and main flash preservation.\n'
 (a.output/'RESULT.txt').write_text(result);print(result.strip())

finally:
 try:command('QUIT')
 except Exception:pass
 client.close()
 try:process.wait(timeout=5)
 except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
 log.close()
