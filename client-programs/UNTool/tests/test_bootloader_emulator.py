#!/usr/bin/env python3
"""Isolated emulator regression: confirmed embedded BootJacker launch without boot writes.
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
 boot=b''.join(memory('FLASH',n,256) for n in range(0xf000,0x10000,256))
 screen_contains('1 of 22')
 for _ in range(20):press(32)
 screen_contains('> Upgrade Bootloader');screen_contains('21 of 22');shot('bootloader-menu')
 press(256);run(60);screen_contains('(A) Open   (B) Cancel');screen_contains('Bootloader: BL API');shot('bootloader-confirm')
 press(1);run(60);screen_contains('Draft:');assert memory('FLASH',0,128)==original
 press(256);run(60);screen_contains('(A) Open   (B) Cancel');press(256)
 embedded=61952+512+3145728+196608
 target=a.bundle.read_bytes()[embedded+512:embedded+640]
 for _ in range(80):
  run(60)
  if memory('FLASH',0,128)==target:break
 else:raise AssertionError('embedded BootJacker did not launch')
 run(180);shot('bootjacker-source-selection')
 assert memory('FLASH',0,128)==target
 assert b''.join(memory('FLASH',n,256) for n in range(0xf000,0x10000,256))==boot
 result='PASS: 22-item menu; bootloader API display; confirmation cancel preserves main; CRC-checked embedded BootJacker launches; installed bootloader unchanged. No write confirmation sent.\n'
 (a.output/'RESULT.txt').write_text(result);print(result.strip())

finally:
 try:command('QUIT')
 except Exception:pass
 client.close()
 try:process.wait(timeout=5)
 except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
 log.close()
