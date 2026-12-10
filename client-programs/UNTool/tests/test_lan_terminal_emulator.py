#!/usr/bin/env python3
"""Isolated emulator regression: Remote Help consent and bundled helper return.
Requires the native CUzeboxEX API and a Bootloader 5.0.6+ HEX. No live ESP or
server is contacted. Supply the self-contained UN_TOOL.UZE release.
"""
import argparse,json,os,socket,subprocess,sys,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--api-tools',type=Path,required=True);p.add_argument('--bootloader',type=Path,required=True);p.add_argument('--bundle',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--resume-only',action='store_true');a=p.parse_args()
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
def press(mask):command(f'SET_INPUT 0 {mask} 4');run(30)
def memory(region,address,count):return bytes(command(f'READ_MEM {region} {address} {count}')['values'])
def screen_contains(text):
 ram=b''.join(memory('SRAM',n,256) for n in range(0,4096,256));assert text.encode() in ram,text
def shot(name):command('SCREENSHOT '+str((a.output/(name+'.png')).resolve()))

try:
 client.wait_ready(15)
 command('EMU_SET resident_bootloader 1');command('EMU_SET resident_bootloader_file '+str(a.bootloader.resolve()));command('EMU_SET frame_limiter 0');command('EMU_SET fast_flash 1')
 command('LOAD_ROM WAIT '+str(a.bundle.resolve()));run(600);shot('startup')
 for _ in range(80):
  try:screen_contains('Draft:');break
  except AssertionError:press(1);run(60)
 else:raise AssertionError('startup did not reach Tools')
 original=memory('FLASH',0,128)
 screen_contains('1 of 27')
 for _ in range(26):press(32)
 screen_contains('> LAN UART terminal');screen_contains('27 of 27');shot('lan-terminal-menu')
 press(256)
 for _ in range(60):
  run(60)
  try:screen_contains('Browser commands can change ESP settings.');break
  except AssertionError:pass
 else:raise AssertionError('LAN helper did not launch')
 shot('lan-terminal-confirm')
 press(1)
 for _ in range(60):
  run(60)
  try:screen_contains('Draft:');break
  except AssertionError:pass
 else:raise AssertionError('LAN helper did not return')
 assert memory('FLASH',0,128)==original
 shot('lan-terminal-cancel-return')
 # Exercise the new calibration helper on the actual AVR, then cancel preview.
 for _ in range(24):press(32)
 screen_contains('> Display calibration');press(256)
 for _ in range(60):
  run(60)
  try:screen_contains('Display calibration');break
  except AssertionError:pass
 else:raise AssertionError('calibration helper did not launch')
 screen_contains('Inset: 3');press(128);screen_contains('Inset: 4');shot('calibration-preview')
 press(1)
 for _ in range(60):
  run(60)
  try:screen_contains('Draft:');break
  except AssertionError:pass
 else:raise AssertionError('calibration cancel did not return')
 assert memory('FLASH',0,128)==original
 for _ in range(5):press(32)
 screen_contains('> Edit password');press(256);run(30)
 screen_contains('WiFi password')
 for _ in range(3):press(256)
 screen_contains('***');screen_contains('3/64 chars');shot('framed-password')
 for _ in range(4):press(1)
 screen_contains('Draft:')
 for _ in range(4):press(16)
 screen_contains('> Account / register');press(256)
 for _ in range(60):
  run(60)
  try:screen_contains('GUEST (LIMITED ACCESS)');break
  except AssertionError:pass
 else:raise AssertionError('embedded enrollment helper did not launch')
 shot('enrollment-handoff');press(2)
 for _ in range(60):
  run(60)
  try:screen_contains('Draft:');break
  except AssertionError:pass
 else:raise AssertionError('enrollment cancellation did not return')
 assert memory('FLASH',0,128)==original

 (a.output/'RESULT.txt').write_text('PASS: native AVR menu, inset dual selection, LAN helper handoff, confirmation/cancel and resident flash preservation. Physical ESP transport remains unverified.\n')
 print('PASS: actual AVR LAN tool selection, bundled helper handoff/cancel/return and main flash preservation')
except Exception:
 try:shot('failure')
 except Exception:pass
 raise
finally:
 try:command('QUIT')
 except Exception:pass
 client.close()
 try:process.wait(timeout=5)
 except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
 log.close()
