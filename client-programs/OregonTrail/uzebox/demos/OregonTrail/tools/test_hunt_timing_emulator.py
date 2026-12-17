#!/usr/bin/env python3
"""Measure actual resident no-ammunition hunt expiry against original timing."""
import argparse,binascii,ctypes as C,hashlib,json,struct
from pathlib import Path
from PIL import Image
from emulator_session import Emulator,ReleasePrograms,symbol
from party_wire import Party,sample_party
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args()
 rom=ROOT/'default/OREGON85.UZE';elf=ROOT/'default/journey-stage/stage.elf';programs=ReleasePrograms(ROOT)
 address=symbol(elf,'oregon_party');key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted')
 def read(emu):return Party.from_buffer_copy(emu.read('SRAM',address,C.sizeof(Party)))
 with Emulator(args.emulator,rom) as emu:
  p=sample_party();p.landmark=2;p.next_landmark=3;p.route=2;p.leg_remaining=119;p.items[2]=0;p.phase=0
  raw=bytes(p);crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,65535)
  emu.write('EEPROM',0x700,b'OSH\1'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)
  emu.wait(lambda:programs.active(emu,'journey',consumed=True),frames=1600);emu.run(140)
  def send(c):
   emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
   emu.write('SRAM',shift,bytes((ord(c),)));emu.write('SRAM',key,bytes((ord(c),)))
   emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
  send('8');send('\r');emu.run(10)
  flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048)
  send(' ');emu.wait(lambda:read(emu).phase==4,step=1,frames=10)
  start=emu.command('GET_STATE')['frame'];emu.run(50)
  for index in range(6):
   path=ROOT/'tests/results'/('hunt_regional_field.png' if index==0 else f'hunt_live_frame_{index}.png')
   emu.screenshot(path)
   assert Image.open(path).convert('RGB').getbbox(),('blank hunting field',index)
   emu.run(1)  # Sample both field parities; never hide a skipped black raster.

  emu.wait(lambda:read(emu).phase==5,step=1,frames=1600)
  elapsed=emu.command('GET_STATE')['frame']-start;q=read(emu)
  assert 1464<=elapsed<=1474,elapsed
  assert q.items[2]==0 and q.hunt_raw_score==0 and q.day==p.day
  assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
  report={'status':'PASS','rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'no_ammunition_hunt_fields':elapsed,
   'original_observed_engine_fields':1463,'logical_ticks':2500,'consecutive_output_samples_without_black_fields':6,'flash_and_eeprom_unchanged':True,'sd_input_files':['OREGON85.UZE'],
   'scope':'Idle no-ammunition duration calibrated from original capture; variable per-path original CPU timing remains open'}
 (ROOT/'tests/results/hunt_timing_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
