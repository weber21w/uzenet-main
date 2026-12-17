#!/usr/bin/env python3
"""Inspect original naming/Matt/store image regions in the actual release ROM."""
import argparse,gzip,hashlib,json
from pathlib import Path
from emulator_session import Emulator,symbol
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';elf=ROOT/'default/bin/OregonTrail85.elf'
 fixture=json.loads(gzip.decompress((ROOT/'tests/fixtures/ima_original.json.gz').read_bytes()));placements=fixture['placements'];reports=[]
 with Emulator(args.emulator,rom) as emu:
  emu.run(500);key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted')
  def send(text):
   for char in text:
    emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.write('SRAM',shift,bytes((ord(char),)));emu.write('SRAM',key,bytes((ord(char),)))
    emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
  def check(index,label):
   case=placements[index]
   def matched():
    art=emu.read('SPIRAM',case['y']*40,case['height']*40)
    crop=bytes(art[y*40+case['x']//7+x] for y in range(case['height']) for x in range(case['width']))
    return hashlib.sha256(crop).hexdigest()==case['crop_sha256']
   try:emu.wait(matched,frames=200,step=4)
   except AssertionError:
    emu.screenshot(ROOT/f'tests/results/store_art_{label}_failure.png');(ROOT/f'tests/results/store_art_{label}_failure.hgr').write_bytes(emu.read('SPIRAM',0,7680));raise
   emu.screenshot(ROOT/f'tests/results/store_art_{label}.png');reports.append(dict(scene=label,original_crop_sha256=case['crop_sha256'],status='MATCH'));print(label,'MATCH',flush=True)
  check(8,'menu_title');check(9,'menu_flourish')
  send('1\r1\r');check(0,'naming');send('a\r\r\r\r\rY');emu.run(140);send('2\r');emu.run(36);send('  ');check(1,'matt');send('  ')
  flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048)
  for menu,index,label in [('2',2,'food'),('3',3,'clothing'),('4',4,'ammunition')]:
   send(menu);check(index,label);send('\x1b')
  assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),scenes=reports,flash_and_eeprom_unchanged_during_purchases=True,sd_input_files=['OREGON85.UZE'],scope='Live AVR title/flourish, naming/Matt and all three restored store illustrations compared byte-for-byte with original IMAGE regions; surrounding text/cursor timing is separate.')
 (ROOT/'tests/results/store_art_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
