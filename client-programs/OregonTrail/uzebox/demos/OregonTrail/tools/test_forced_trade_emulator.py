#!/usr/bin/env python3
"""Exercise resident forced replacement and pending-day recovery in the AVR ROM."""
import argparse,binascii,ctypes as C,hashlib,json,struct,subprocess,tempfile
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from party_wire import Party,sample_party
from verify_trade_game import Offer
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args()
 rom=ROOT/'default/OREGON85.UZE';elf=ROOT/'default/journey-stage/stage.elf';programs=ReleasePrograms(ROOT)
 address=symbol(elf,'oregon_party');key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted');view=symbol(elf,'oregon_trade_view')
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'rules.so';subprocess.run(['cc','-shared','-fPIC',*[str(ROOT/n) for n in ('trade_game.c','daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party)
  lib.OregonTradePrepare.argtypes=[ptr,C.POINTER(Offer)];lib.OregonTradeAccept.argtypes=[ptr,C.POINTER(Offer)]
  lib.OregonDailyRefreshFactors.argtypes=[ptr,C.c_uint8];lib.OregonDailyAdvance.argtypes=[ptr,C.c_uint8,C.c_uint8];lib.OregonJourneyResolveBlock.argtypes=[ptr]
  cases=json.loads((ROOT/'tests/fixtures/trade_math_original.json').read_text())['cases']
  for case in cases:
   p=sample_party();p.landmark=2;p.next_landmark=3;p.route=2;p.leg_remaining=119;p.leg_prompt=1;p.crossed=1
   p.items[:]=case['items'];p.items[3]=0;p.condition[:]=[0]*5;p.duration[:]=[0]*5
   p.weather=2;p.temperature=2;p.precip=0;p.weather_ready=1;p.random_state[:]=bytes.fromhex(case['seed']);p.random_ready=1
   p.simulation_flags=8|case['half'];p.blocked_item=4;p.pending_acute=20
   lib.OregonDailyRefreshFactors(C.byref(p),0);expected=Party.from_buffer_copy(bytes(p));o=Offer();lib.OregonTradePrepare(C.byref(expected),C.byref(o))
   if o.status==2 and o.receive_item==3 and o.give_item==2:break
  else:raise AssertionError('no deterministic replacement trade case')
  assert lib.OregonTradeAccept(C.byref(expected),C.byref(o));lib.OregonDailyAdvance(C.byref(expected),1,0);lib.OregonJourneyResolveBlock(C.byref(expected))
  with Emulator(args.emulator,rom) as emu:
   raw=bytes(p);crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,65535)
   emu.write('EEPROM',0x700,b'OSH\1'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)
   emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140)
   def read():return Party.from_buffer_copy(emu.read('SRAM',address,C.sizeof(Party)))
   def send(c):
    emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
    emu.write('SRAM',shift,bytes((ord(c),)));emu.write('SRAM',key,bytes((ord(c),)))
    emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
   assert bytes(read())==bytes(p)
   flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048)
   emu.command('BREAK SET 0x7818');emu.flash_guard_addresses={0x7818}
   send('1');send('\r');emu.run(20)
   assert bytes(read())==bytes(p),'Continue bypassed a missing wagon wheel'
   emu.screenshot(ROOT/'tests/results/forced_spare_block.png');send(' ');emu.run(20)
   send('7');send('\r');emu.wait(lambda:emu.read('SRAM',view,1)==b'\3',step=1)
   emu.screenshot(ROOT/'tests/results/forced_spare_offer.png');send('Y')
   emu.wait(lambda:read().day==expected.day and read().blocked_item==0,step=1);emu.run(20)
   q=read();assert bytes(q)==bytes(expected),(bytes(q).hex(),bytes(expected).hex())
   assert q.simulation_flags&8 and q.pending_acute==0 and q.items[3]==o.receive_count-1
   resumed=Party.from_buffer_copy(bytes(expected));resumed.simulation_flags&=~8;lib.OregonDailyAdvance(C.byref(resumed),0,0)
   send('1');send('\r');emu.wait(lambda:read().day==resumed.day,step=1,frames=200)
   q=read();assert bytes(q)==bytes(resumed),(bytes(q).hex(),bytes(resumed).hex())
   emu.press(8);emu.run(20)
   assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
   report={'status':'PASS','rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'sd_input_files':['OREGON85.UZE'],'blocked_continue_preserves_party':True,'accepted_replacement_consumed':1,'trade_rest_day_and_pending_travel_day_match_native':True,'event_scan_not_repeated_on_resume':True,'flash_and_eeprom_unchanged':True,'scope':'Actual AVR command/trade/pending-day path from an explicit source-boundary checkpoint; alternate original full-run input capture remains separate'}
 (ROOT/'tests/results/forced_trade_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
