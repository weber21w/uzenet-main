#!/usr/bin/env python3
"""Drive alternate river choices in the actual resident Uzebox executable."""
import argparse,ctypes as C,gzip,hashlib,json,re,subprocess,time
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed
from party_wire import Party
from verify_river_branches import ROOT,FIXTURE,party_from_source,assert_state

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--scenario',action='append');ap.add_argument('--presentation-output',type=Path);args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['journey'];f=json.loads(gzip.decompress(FIXTURE.read_bytes()));dis=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True)
 body=re.search(r'^\w+ <show_river_result[^>]*>:\n.*?(?=\n\n)',dis,re.M|re.S);assert body;returns=[int(m[1],16)//2 for m in re.finditer(r'^\s*([0-9a-f]+):.*\bjmp\b[^\n]*<__epilogue_restores__',body[0],re.M)];assert len(returns)==1;marker=returns[0];entry=int(body[0].split()[0],16)//2
 view_addr=symbol(elf,'oregon_river_view');key=symbol(elf,'bufferedKey');shifted=symbol(elf,'bufferedKeyShifted');results=[]
 for case in f['cases']:
  if args.scenario and case['scenario']not in args.scenario:continue
  print('Starting',case['scenario'],flush=True)
  with Emulator(args.emulator,rom)as emu:
   p=party_from_source(case['phases']['river']);seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140)
   read=lambda:Party.from_buffer_copy(emu.read('SRAM',programs.party['journey'],C.sizeof(Party)))
   view=lambda:emu.read('SRAM',view_addr,1)[0]
   assert_state(read(),case['phases']['river'])
   flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048);guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
   for address in guards:emu.command(f'BREAK SET {address}')
   emu.flash_guard_addresses=guards
   def keys(text):
    for ch in text:
     emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.write('SRAM',shifted,bytes((ord(ch),)));emu.write('SRAM',key,bytes((ord(ch),)));emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
   keys('1\r');emu.wait(lambda:view()==1);emu.press(8);emu.wait(lambda:view()==2);assert_state(read(),case['menus'][0])
   for i in range(case['camp_days']):
    keys('4\r');emu.wait(lambda:view()==3);emu.press(8);emu.wait(lambda:view()==2);assert_state(read(),case['menus'][i+1])
   keys(str(case['method'])+'\r')
   if case['method']==3:emu.run(20);assert_state(read(),case['phases']['accepted']);keys('Y')
   backdrop=None
   if args.presentation_output:
    args.presentation_output.mkdir(parents=True,exist_ok=True)
    emu.wait(lambda:view()==4,frames=1000,step=1)
    emu.flash_guard_addresses=None;emu.command(f'BREAK SET {entry}');emu.command('RUN_FRAMES 2500')
    for _ in range(4000):
     if emu.command('GET_STATE')['paused']:break
     time.sleep(.002)
    else:raise AssertionError('crossing result entry did not stop')
    hit=emu.command('RUN_STATUS');assert hit['break_hit']and hit['break_addr']==entry,hit
    backdrop=emu.read('SPIRAM',0,7680)
    (args.presentation_output/(case['scenario']+'-backdrop.hgr')).write_bytes(backdrop)
    emu.command(f'BREAK CLEAR {entry}');emu.command('STEP_INTO')
    emu.flash_guard_addresses=guards
   emu.wait(lambda:view()==5,frames=2000,step=4);assert_state(read(),case['phases']['animated'],True)
   if backdrop is not None:
    emu.run(8);result_hgr=emu.read('SPIRAM',0,7680)
    unchanged=[i for i in range(7680)if i//40<184 and not(i//40>=60 and 4<=i%40<34)]
    assert all(result_hgr[i]==backdrop[i]for i in unchanged),'river picture outside dialog changed'
    assert any(backdrop[24*40:60*40]),'crossing picture missing'
    (args.presentation_output/(case['scenario']+'-result.hgr')).write_bytes(result_hgr)
    emu.screenshot(args.presentation_output/(case['scenario']+'-display.png'),display=True)

   screenshot=ROOT/'tests/results'/('river86-'+case['scenario']+'.png');emu.screenshot(screenshot)
   # Stop after the real result acknowledgment and compaction, before the
   # caller begins another leg and refreshes its cached travel factors.
   emu.command(f'BREAK SET {marker}');emu.flash_guard_addresses=None;emu.command('SET_INPUT 0 8 1');emu.command('RUN_FRAMES 40')
   for _ in range(3000):
    if emu.command('GET_STATE')['paused']:break
    time.sleep(.002)
   else:raise AssertionError('result compaction did not stop')
   stopped=emu.command('RUN_STATUS');assert stopped['break_hit']and stopped['break_addr']==marker,('programming/SPM or missing result return',stopped);actual=read();assert_state(actual,case['phases']['returned']);assert programs.active(emu,'journey',consumed=True)
   assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
   result=dict(scenario=case['scenario'],camp_days=case['camp_days'],ferry_days=case['ferry_days'],date=[actual.year,actual.month,actual.day],items=list(actual.items),survivors=actual.alive.bit_count(),names=[n.value.decode()for n in actual.names],conditions=list(actual.condition),durations=list(actual.duration),rng=bytes(actual.random_state).hex(),source_numeric_state_and_cached_factors_exact=True,initial_checkpoint_only=True,programming_or_spm_hits=0,flash_bytes_unchanged=65536,eeprom_bytes_unchanged=2048,journey_resident=True)
   if backdrop is not None:result['backdrop_unchanged_bytes_outside_dialog']=len(unchanged)
   results.append(result);print(json.dumps(result),flush=True)
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),complete_crossings=len(results),sd_input_files=['OREGON85.UZE'],cases=results,scope='Actual resident AVR menu/input, camp, ferry offer/payment/wait, failed ford/float animation and result acknowledgment/death compaction. Original comparisons are exact for tested numeric/RNG/inventory/name/condition/cache state. Initial river checkpoints are labeled seeds; no later gameplay-state injection. No pixel/timing, complete-route or hardware claim.')
 name='river_branches_emulator'+('-selected'if args.scenario else '')+'.json';(ROOT/'tests/results'/name).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
