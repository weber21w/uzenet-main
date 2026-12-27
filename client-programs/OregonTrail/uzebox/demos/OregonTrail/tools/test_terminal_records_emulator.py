#!/usr/bin/env python3
"""Verify terminal epitaph/Top Ten writes inside a single-file release."""
import argparse,binascii,ctypes as C,hashlib,json,struct,subprocess,tempfile
from PIL import Image
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from party_wire import Party,sample_party
from applesoft_float import encode
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--tomb-only',action='store_true');args=ap.parse_args()
 rom=ROOT/'default/OREGON85.UZE';elf=ROOT/'default/bin/OregonTrail85.elf';programs=ReleasePrograms(ROOT)
 key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted');tomb=symbol(elf,'oregon_tomb_view')
 report={'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'sd_input_files':['OREGON85.UZE']}
 def seed(emu,p):
  raw=bytes(p);crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,65535)
  emu.write('EEPROM',0x700,b'OSH\1'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)
 def send(emu,text):
  for c in text:
   emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=400)
   emu.write('SRAM',shift,bytes((ord(c),)));emu.write('SRAM',key,bytes((ord(c),)))
   emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=400);emu.run(4)
 with Emulator(args.emulator,rom) as emu:
  p=sample_party();p.phase=3;p.alive=0;p.condition[:]=[-1]*5;p.names[0].value=b'ALICE';p.landmark=2;p.next_landmark=3
  p.leg_remaining=69;p.leg_frac=32;p.simulation[5][:]=encode(69.125);p.simulation_flags=2
  seed(emu,p);emu.wait(lambda:emu.read('SRAM',tomb,1)==b'\1',step=1,frames=1600)
  flash=emu.read('FLASH',0,65536);emu.screenshot(ROOT/'tests/results/terminal_tomb.png');send(emu,' ')
  emu.wait(lambda:emu.read('SRAM',tomb,1)==b'\2',step=1);send(emu,'Y');emu.wait(lambda:emu.read('SRAM',tomb,1)==b'\3',step=1)
  emu.run(8)
  for _ in range(3):
   path=ROOT/'tests/results/terminal_tomb_edit_idle.png';emu.screenshot(path)
   assert Image.open(path).convert('RGB').getbbox(),'epitaph editor blanked during idle'
   emu.run(1)
  report['epitaph_idle_visible_samples']=3
  send(emu,'PEPERONY AND CHEASE\r');emu.wait(lambda:emu.read('SRAM',tomb,1)==b'\4',step=1)
  assert emu.read('EEPROM',0x400,1)!=b'G','epitaph saved before confirmation'
  send(emu,'N');emu.wait(lambda:emu.read('SRAM',tomb,1)==b'\5',step=1)
  raw=emu.read('EEPROM',0x400,262);assert raw[:3]==b'G\2\0'
  assert int.from_bytes(raw[4:6],'little')==binascii.crc_hqx(raw[6:],65535)
  assert raw[6:].split(b'\r')[:4]==[b'302',b'69.125',b'ALICE',b'PEPERONY AND CHEASE']
  assert emu.read('FLASH',0,65536)==flash
  report['terminal_epitaph']={'status':'PASS','confirmation_before_write':True,'actual_eeprom_record_crc':True,'route':302,'remaining':69.125,'flash_unchanged':True}
  emu.screenshot(ROOT/'tests/results/terminal_epitaph_saved.png')
 if not args.tomb_only:
  score_view=symbol(elf,'oregon_score_view')
  with tempfile.TemporaryDirectory() as d:
   so=Path(d)/'score.so';subprocess.run(['cc','-shared','-fPIC',str(ROOT/'raft_game.c'),str(ROOT/'oregon_float.c'),str(ROOT/'oregon_random.c'),'-o',str(so)],check=True)
   lib=C.CDLL(str(so));lib.OregonArrivalScore.argtypes=[C.POINTER(Party)];lib.OregonArrivalScore.restype=C.c_uint32
   p=sample_party();p.phase=2;p.landmark=p.next_landmark=17;p.leg_remaining=0;points=lib.OregonArrivalScore(C.byref(p))
  with Emulator(args.emulator,rom) as emu:
   seed(emu,p);emu.wait(lambda:emu.read('SRAM',score_view,1)==b'\1',step=1,frames=1600)
   flash=emu.read('FLASH',0,65536);send(emu,'WRONG\r');emu.wait(lambda:emu.read('SRAM',score_view,1)==b'\2',step=1)
   assert emu.read('EEPROM',0x610,1)!=b'H'
   send(emu,'Y');emu.wait(lambda:emu.read('SRAM',score_view,1)==b'\1',step=1)
   send(emu,'UZETRAIL\r');emu.wait(lambda:emu.read('SRAM',score_view,1)==b'\2',step=1)
   send(emu,'N');emu.wait(lambda:emu.read('SRAM',score_view,1)==b'\0',step=1)
   raw=emu.read('EEPROM',0x610,218);assert raw[:4]==b'HS\1\x0a'
   assert int.from_bytes(raw[4:6],'little')==binascii.crc_hqx(raw[8:],65535)
   original=(ROOT/'reference/extracted/side1/HISCORE.SEQ').read_bytes().split(b'\r')[:30]
   expected=[(original[i].decode(),int(original[i+1]),['Trail guide','Adventurer','Greenhorn'].index(original[i+2].decode())) for i in range(0,30,3)]
   rank=next(i for i,r in enumerate(expected) if points>r[1]);expected.insert(rank,('UZETRAIL',points,(points<6000)+(points<3000)));expected=expected[:10]
   actual=[]
   for i in range(10):
    entry=raw[8+i*21:8+(i+1)*21];actual.append((entry[:16].split(b'\0')[0].decode(),int.from_bytes(entry[16:20],'little'),entry[20]))
   assert actual==expected,(actual,expected)
   assert emu.read('FLASH',0,65536)==flash
   eeprom=emu.read('EEPROM',0,2048);emu.run(30);send(emu,'3\r');emu.run(180)
   emu.screenshot(ROOT/'tests/results/persistent_top_ten.png');assert emu.read('EEPROM',0,2048)==eeprom
   report['terminal_top_ten']={'status':'PASS','points':points,'rank':rank+1,'name':'UZETRAIL','correction_before_save':True,'all_ten_eeprom_rows_verified':True,'read_only_menu_preserves_eeprom':True,'flash_unchanged':True}
 (ROOT/'tests/results/terminal_records_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
