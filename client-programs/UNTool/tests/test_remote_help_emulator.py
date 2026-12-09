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
def press(mask):command(f'SET_INPUT 0 {mask} 4');run(10)
def memory(region,address,count):return bytes(command(f'READ_MEM {region} {address} {count}')['values'])
def screen_contains(text):
 ram=b''.join(memory('SRAM',n,256) for n in range(0,4096,256));assert text.encode() in ram,text
def shot(name):command('SCREENSHOT '+str((a.output/(name+'.png')).resolve()))

try:
 client.wait_ready(15)
 command('EMU_SET resident_bootloader 1');command('EMU_SET resident_bootloader_file '+str(a.bootloader.resolve()));command('EMU_SET frame_limiter 0');command('EMU_SET fast_flash 1')
 command('LOAD_ROM WAIT '+str(a.bundle.resolve()));run(600)
 if a.resume_only:
  for _ in range(80):
   press(1)
   try:screen_contains('Draft:');break
   except AssertionError:run(60)
  else:raise AssertionError('startup did not reach Tools')
 if not a.resume_only:
  for _ in range(80):
   press(1)
   try:screen_contains('Draft:');break
   except AssertionError:run(60)
  else:raise AssertionError('startup did not reach Tools')
  original=memory('FLASH',0,128)
  screen_contains('1 of 23')
  for _ in range(22):press(32)
  screen_contains('> Request Remote Help');screen_contains('23 of 23');shot('remote-help-menu')
  press(256)
  for _ in range(60):
   run(60)
   try:screen_contains('Original 10-minute expiry survives resets and reconnects.');break
   except AssertionError:pass
  else:
   shot('helper-launch-failed');raise AssertionError('Remote Help helper did not launch')
  shot('remote-help-confirm')
  press(1)
  for _ in range(60):
   run(60)
   try:screen_contains('Draft:');break
   except AssertionError:pass
  else:
   shot('helper-return-failed');raise AssertionError('Remote Help helper did not return')
  assert memory('FLASH',0,128)==original
  shot('remote-help-cancel-return')
 # MAIN SCREEN is a real UNTool reset action: it must resume enabled help
 # without another consent prompt, preserving the SPI record.
 import struct,binascii
 record=bytearray(32);record[:4]=b'UZRH';record[4]=1;record[6:14]=b'A123B456'
 struct.pack_into('<IHH',record,14,1900000600,590,2)
 struct.pack_into('<H',record,30,binascii.crc_hqx(record[4:30],0xffff))
 command('PAUSE')
 command('WRITE_MEM SPIRAM '+str(65536+0xd300)+' '+' '.join(map(str,record)))
 command('RESUME');press(1) # B / MAIN SCREEN resets the ESP, then resumes help.
 for _ in range(90):
  run(60)
  try:screen_contains('Reconnecting saved TLS; original expiry retained.');break
  except AssertionError:pass
 else:
  shot('reset-resume-failed');raise AssertionError('MAIN SCREEN reset did not automatically resume help')
 assert memory('SPIRAM',65536+0xd300,4)==b'UZRH'
 shot('automatic-resume-after-reset')
 press(1)
 for _ in range(90):
  run(60)
  if memory('SPIRAM',65536+0xd300,1)==b'\x00':break
 else:raise AssertionError('End Remote Help did not clear persistent enable record')
 shot('end-help-cleared')

 result=('PASS: MAIN SCREEN / ESP reset automatically resumes from SPI RAM; End clears the persistent marker.\n' if a.resume_only else 'PASS: bundled consent/cancel/return, MAIN SCREEN / ESP reset auto-resume from SPI RAM and End clears the marker.\n')
 (a.output/'RESULT.txt').write_text(result);print(result.strip())

finally:
 try:command('QUIT')
 except Exception:pass
 client.close()
 try:process.wait(timeout=5)
 except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
 log.close()
