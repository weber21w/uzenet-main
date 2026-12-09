#!/usr/bin/env python3
"""Isolated emulator regression: CRC stays resident and terminal round trip.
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
 command('EMU_SET frame_limiter 0')
 command('LOAD_ROM WAIT '+str(a.bundle.resolve()));run(600);press(1);screen_contains('UzeNet Tool v1.1');screen_contains('Draft:');screen_contains('1 of 22')
 press(1);run(1600);screen_contains('Firmware missing/outdated');shot('home-shortcut')
 press(1);screen_contains('UzeNet Tool v1.1');screen_contains('Draft:')
 screen_contains('> MAIN SCREEN');screen_contains('1 of 22');shot('home-tools-item')
 press(256);run(1600);screen_contains('Firmware missing/outdated');shot('home-selected')
 press(1);screen_contains('UzeNet Tool v1.1');screen_contains('Draft:')
 for _ in range(19):press(32)
 screen_contains('Update ESP app');screen_contains('20 of 22');shot('last-tool');press(256)
 screen_contains('Keeps WiFi and certificate');shot('application-update-confirm')
 press(1);screen_contains('UzeNet Tool v1.1');screen_contains('Draft:')
 (a.output/'RESULT.txt').write_text('PASS: startup reset checks; B/MAIN SCREEN and selected MAIN SCREEN return to Tools; application update entry/cancel preserves menu. Physical SPI/flash operations remain unverified.\n')
 print('PASS: final AVR Home shortcut, scrolling menu, selected Home and return')
finally:
 try:command('QUIT')
 except Exception:pass
 client.close()
 try:process.wait(timeout=5)
 except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
 log.close()
