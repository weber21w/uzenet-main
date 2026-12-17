#!/usr/bin/env python3
"""Visit a persisted tombstone through the resident journey input path."""
import argparse,binascii,ctypes as C,hashlib,json,struct
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import party_from_original,seed

ROOT=Path(__file__).resolve().parents[1]

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args()
 rom=ROOT/'default/OREGON85.UZE';elf=ROOT/'default/journey-stage/stage.elf';programs=ReleasePrograms(ROOT)
 key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted');view=symbol(elf,'oregon_grave_view');address=symbol(elf,'oregon_party')
 p=party_from_original(json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())['checkpoints']['after_trade_day']['state'])
 p.crossed=p.leg_prompt=1
 # Same four source file fields as a terminal save, plus preserved trailing data.
 raw=bytearray((ROOT/'reference/extracted/side1/TOMB.SEQ').read_bytes())
 text=b'302\r69.125\rALICE\rPEPERONY AND CHEASE\r';raw[:len(text)]=text
 saved=b'G\2\0\0'+struct.pack('<H',binascii.crc_hqx(raw,65535))+raw
 with Emulator(args.emulator,rom) as emu:
  emu.write('EEPROM',0x400,saved);seed(emu,p)
  emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140)
  def send(c):
   emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=400)
   emu.write('SRAM',shift,bytes((ord(c),)));emu.write('SRAM',key,bytes((ord(c),)))
   emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=400)
  flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048)
  emu.command('BREAK SET 0x7818');emu.flash_guard_addresses={0x7818}
  send('1');send('\r');emu.wait(lambda:emu.read('SRAM',view,1)==b'\1',step=1,frames=500)
  party=emu.read('SRAM',address,C.sizeof(p));send('Y')
  emu.wait(lambda:emu.read('SRAM',view,1)==b'\2',step=1)
  art=emu.read('SPIRAM',0,192*40);original=(ROOT/'data/generated/landmarks/TS.hgr').read_bytes()
  assert art[:62*40]==original[:62*40],'tombstone artwork differs from the original PCK'
  assert art[62*40:107*40]!=original[62*40:107*40],'tombstone inscription was not drawn'
  assert art[107*40:]==original[107*40:],'outside inscription region differs'
  assert emu.read('SRAM',address,C.sizeof(p))==party,'viewing the grave advanced gameplay'
  emu.screenshot(ROOT/'tests/results/persistent_grave_visit.png');emu.run(40)
  assert emu.read('SRAM',address,C.sizeof(p))==party,'waiting at the grave advanced gameplay'
  assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
  emu.press(8);emu.wait(lambda:emu.read('SRAM',view,1)==b'\0',step=1)
  assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
 report={'status':'PASS','rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'sd_input_files':['OREGON85.UZE'],'persisted_record_visited':True,'source_tombstone_art_preserved':True,'viewing_preserves_full_party':True,'flash_and_eeprom_unchanged':True,'scope':'Actual resident Y/continue path from a labeled mid-leg checkpoint and valid persisted grave; terminal writing is tested separately'}
 (ROOT/'tests/results/grave_visit_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
