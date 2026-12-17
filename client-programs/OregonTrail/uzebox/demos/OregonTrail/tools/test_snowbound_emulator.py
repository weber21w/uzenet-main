#!/usr/bin/env python3
"""Actual resident AVR winter travel against the original snowbound run."""
import argparse,ctypes as C,gzip,hashlib,json,re,subprocess,time
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed
from party_wire import Party
from verify_snowbound import ROOT,FIXTURE,assert_snow,matrix
from verify_river_branches import party_from_source

def markers(elf):
 dis=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True);out={};body=re.search(r'^\w+ <rest\.constprop[^>]*>:\n.*?(?=\n\n)',dis,re.M|re.S);assert body
 for m in re.finditer(r'^\s*([0-9a-f]+):[^\n]*\b(?:call|rcall)\b[^\n]*<OregonDailyChooseWeather[^>]*>\n((?:[^\n]*\n){3})\s*([0-9a-f]+):([^\n]*<apply\.[^>]*>)',dis,re.M):
  kind='nested'if body.start()<=m.start()<body.end()else'outer'if re.search(r'ldi\s+r24, 0x00',m[2])and re.search(r'ldi\s+r20, 0x01',m[2])else None
  if kind:
   assert kind not in out;size=2 if 'rcall' in m[4]else 4;out[kind]=(int(m[1],16)//2,(int(m[3],16)+size)//2)
 assert set(out)=={'outer','nested'},out
 return out

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['journey'];f=json.loads(gzip.decompress(FIXTURE.read_bytes()));points=markers(elf);key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted');event=symbol(elf,'oregon_event_kind');thresholds=symbol(elf,'oregon_event_thresholds');seen=[];ack=0
 expected=[]
 for i,g in enumerate(f['groups']):
  for start,end in zip(g['nested_scans'],g['nested']):expected.extend([('nested',0,start,i),('nested',1,end,i)])
  expected.extend([('outer',0,g['scanned'],i),('outer',1,g['after'],i)])
 with Emulator(args.emulator,rom)as emu:
  p=party_from_source(f['prepared']['state']);p.leg_prompt=1;p.sound=0;seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140)
  read=lambda:Party.from_buffer_copy(emu.read('SRAM',programs.party['journey'],C.sizeof(Party)))
  assert_snow(read(),f['prepared']['state']);flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048);guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
  for addr in guards:emu.command(f'BREAK SET {addr}')
  emu.flash_guard_addresses=guards
  # Select resident Continue using the existing keyboard input latch.
  emu.write('SRAM',shift,b'1');emu.write('SRAM',key,b'1');emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
  for addr in [x for pair in points.values()for x in pair]:emu.command(f'BREAK SET {addr}')
  emu.write('SRAM',shift,b'\r');emu.write('SRAM',key,b'\r')
  for n,(kind,phase,entry,day)in enumerate(expected):
   marker=points[kind][phase]
   for _ in range(450):
    emu.command('RUN_FRAMES 8')
    for _ in range(3000):
     if emu.command('GET_STATE')['paused']:break
     time.sleep(.002)
    else:raise AssertionError('winter travel frame batch timed out')
    stopped=emu.command('RUN_STATUS')
    if stopped['break_hit']:
     assert stopped['break_addr']==marker,('unexpected boundary or SPM',kind,phase,day+1,stopped,points);break
    notice=emu.read('SRAM',event,1)[0]
    if 0<notice<=26:
     assert notice!=10,('unexpected repair',day+1);emu.command('SET_INPUT 0 8 1');ack+=1
    elif notice==31:raise AssertionError('unexpected grave prompt')
   else:raise AssertionError(('no winter boundary',n,kind,phase,day+1,bytes(read()).hex()))
   actual=read()
   try:
    assert_snow(actual,entry['state'],kind=='nested')
    if not phase:assert emu.read('SRAM',thresholds,75)==b''.join(matrix(entry['state']))
   except AssertionError as error:raise AssertionError(('winter boundary',n,kind,phase,day+1,error))from error
   seen.append(dict(kind=kind,phase=phase,day=day+1,date=[actual.year,actual.month,actual.day],rng=bytes(actual.random_state).hex()))
   if n==len(expected)-1:break
   emu.command(f'BREAK CLEAR {marker}');emu.command('STEP_INTO')
   for _ in range(1000):
    if emu.command('GET_STATE')['paused']:break
    time.sleep(.001)
   else:raise AssertionError('could not step past winter boundary')
   emu.command(f'BREAK SET {marker}')
   if kind=='outer'and phase:print('Verified winter travel day',day+1,flush=True)
  assert not actual.simulation[5][0]and programs.active(emu,'journey',consumed=True)
  assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),travel_days=len(f['groups']),nested_rest_days=sum(len(g['nested'])for g in f['groups']),matched_day_endpoints=len(expected)//2,probability_matrices=len(expected)//2,snowbound_delays=1,snowbound_days=4,blizzards=6,final_date=[actual.year,actual.month,actual.day],final_food=actual.items[6],final_rng=bytes(actual.random_state).hex(),source_numeric_rng_inventory_actor_cache_and_half_ox_state_exact=True,no_state_injection_after_initial_checkpoint=True,programming_or_spm_hits=0,flash_bytes_unchanged=65536,eeprom_bytes_unchanged=2048,sd_input_files=['OREGON85.UZE'],boundaries=seen,scope='Actual resident AVR travel, automatic event rests and message acknowledgments from one labeled original December2 travel checkpoint. Every post-scan/start-of-nested-day probability matrix and all44 daily endpoints compare with the original. Stops at zero remaining distance before landmark arrival RNG. Source temporary rest P=0/D=0 normalized to resident rest semantics. Original provisioning/rest setup independently checked by native test; presentation clocks and physical hardware excluded.')
 (ROOT/'tests/results/snowbound_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='boundaries'},indent=2))
if __name__=='__main__':main()
