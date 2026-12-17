#!/usr/bin/env python3
"""Verify every actual AVR rest day through winter/starvation and terminal death."""
import argparse,ctypes as C,gzip,hashlib,json,re,subprocess,time
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed
from party_wire import Party
from verify_survival_rules import ROOT,FIXTURE,assert_survival
from verify_river_branches import party_from_source

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--scenario',action='append');args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['journey'];fixture=json.loads(gzip.decompress(FIXTURE.read_bytes()));dis=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True)
 body=re.search(r'^\w+ <rest_days_menu[^>]*>:\n.*?(?=\n\n)',dis,re.M|re.S);assert body;calls=[(int(m[1],16)+4)//2 for m in re.finditer(r'^\s*([0-9a-f]+):.*\bcall\b[^\n]*<trail_advance_one_day[^>]*>',body[0],re.M)];assert len(calls)==1;marker=calls[0];key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted');event=symbol(elf,'oregon_event_kind');results=[]
 for case in fixture['cases']:
  if args.scenario and case['scenario']not in args.scenario:continue
  print('Starting',case['scenario'],flush=True)
  with Emulator(args.emulator,rom)as emu:
   initial=party_from_source(case['blocks'][0]['begin']['state']);seed(emu,initial);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);read=lambda:Party.from_buffer_copy(emu.read('SRAM',programs.party['journey'],C.sizeof(Party)));assert_survival(read(),case['blocks'][0]['begin']['state'])
   flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048);guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
   for addr in guards:emu.command(f'BREAK SET {addr}')
   emu.flash_guard_addresses=guards
   def keys(text):
    for ch in text:
     emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.write('SRAM',shift,bytes((ord(ch),)));emu.write('SRAM',key,bytes((ord(ch),)));emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
   def step():
    emu.command(f'BREAK CLEAR {marker}');emu.command('STEP_INTO')
    for _ in range(1000):
     if emu.command('GET_STATE')['paused']:break
     time.sleep(.001)
    else:raise AssertionError('could not step past day boundary')
    emu.command(f'BREAK SET {marker}')
   checked=notices=0;terminal=False;distance=bytes(initial.simulation[5]);pace=initial.pace
   for block_index,block in enumerate(case['blocks']):
    assert_survival(read(),block['begin']['state']);keys('6\r9');emu.command(f'BREAK SET {marker}');emu.write('SRAM',shift,b'\r');emu.write('SRAM',key,b'\r')
    for d in block['days']:
     for _ in range(300):
      emu.command('RUN_FRAMES 8')
      for _ in range(2000):
       if emu.command('GET_STATE')['paused']:break
       time.sleep(.002)
      else:raise AssertionError('rest frame batch timed out')
      stopped=emu.command('RUN_STATUS')
      if stopped['break_hit']:
       assert stopped['break_addr']==marker,('bootloader/SPM during ordinary rest',stopped);break
      kind=emu.read('SRAM',event,1)[0]
      if kind:
       assert kind in (3,4),('unexpected event during rest',kind);emu.command('SET_INPUT 0 8 1');notices+=1
     else:raise AssertionError('rest day did not complete')
     actual=read();expected=d.get('after',block.get('terminal'));assert expected is not None
     try:assert_survival(actual,expected['state'],True)
     except AssertionError as error:raise AssertionError((case['scenario'],checked+1,error))from error
     assert bytes(actual.simulation[5])==distance and actual.pace==pace;checked+=1
     if not actual.alive:
      assert actual.phase==3;terminal=True;break
     step()
    if terminal:break
    emu.command(f'BREAK CLEAR {marker}');emu.run(45);assert_survival(read(),block['end']['state'])
    if (block_index+1)%5==0:print(case['scenario'],'verified',checked,'days',flush=True)
   assert terminal and checked==case['days'];assert programs.active(emu,'journey',consumed=True);assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
   result=dict(scenario=case['scenario'],actual_day_endpoints=checked,rest_blocks=block_index+1,terminal_date=[actual.year,actual.month,actual.day],terminal_rng=bytes(actual.random_state).hex(),source_numeric_rng_inventory_actor_cache_state_exact=True,terminal_population=actual.alive.bit_count(),no_state_injection_after_initial_checkpoint=True,ordinary_rest_programming_or_spm_hits=0,flash_bytes_unchanged=65536,eeprom_bytes_unchanged=2048,terminal_stopped_before_story_handoff=True);results.append(result);print(json.dumps(result),flush=True)
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),cases=results,sd_input_files=['OREGON85.UZE'],scope='Actual resident AVR rest menus, medical acknowledgments and every completed/terminal day through two original starvation/winter variants. Initial checkpoint only, no later state injection. Terminal stops immediately after last medical removal, before allowed story/score/epitaph handoff. Presentation timing, travel events and physical hardware excluded.')
 (ROOT/'tests/results'/('survival_emulator'+('-selected'if args.scenario else '')+'.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
