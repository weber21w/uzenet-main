#!/usr/bin/env python3
"""Actual resident AVR menus for complete original rare river histories."""
import argparse,ctypes as C,gzip,hashlib,json,re,subprocess,time
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed
from party_wire import Party
from verify_rare_rivers import ROOT,FIXTURE
from verify_river_branches import party_from_source,assert_state

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--scenario',action='append');args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['journey'];f=json.loads(gzip.decompress(FIXTURE.read_bytes()));dis=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True);body=re.search(r'^\w+ <show_river_result[^>]*>:\n.*?(?=\n\n)',dis,re.M|re.S);assert body;returns=[int(m[1],16)//2 for m in re.finditer(r'^\s*([0-9a-f]+):.*\bjmp\b[^\n]*<__epilogue_restores__',body[0],re.M)];assert len(returns)==1;marker=returns[0];view_addr=symbol(elf,'oregon_river_view');key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted');results=[]
 for case in f['cases']:
  if args.scenario and case['scenario']not in args.scenario:continue
  print('Starting',case['scenario'],flush=True);phases=case['phases'];spec=case['spec']
  with Emulator(args.emulator,rom)as emu:
   p=party_from_source(phases['river'][0]['state']);seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);read=lambda:Party.from_buffer_copy(emu.read('SRAM',programs.party['journey'],C.sizeof(Party)));view=lambda:emu.read('SRAM',view_addr,1)[0];assert_state(read(),phases['river'][0]['state'])
   flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048);guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
   for address in guards:emu.command(f'BREAK SET {address}')
   emu.flash_guard_addresses=guards
   def keys(text):
    for ch in text:
     emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.write('SRAM',shift,bytes((ord(ch),)));emu.write('SRAM',key,bytes((ord(ch),)));emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
   keys('1\r');emu.wait(lambda:view()==1);emu.press(8);emu.wait(lambda:view()==2);assert_state(read(),phases['menu'][0]['state'])
   for i in range(spec['camps']):
    keys(('3'if p.landmark==2 else'4')+'\r');emu.wait(lambda:view()==3);emu.press(8);emu.wait(lambda:view()==2);assert_state(read(),phases['menu'][i+1]['state'])
   method_cursor=0
   for i,(method,answer)in enumerate(spec['choices']):
    entry=phases['method'][method_cursor];method_cursor+=1;assert_state(read(),entry['state']);keys(str(method)+'\r')
    if method==3 and entry['state']['scalars']['RD']>=2.5:
     emu.run(20)
     if answer=='Y':assert_state(read(),phases['method'][method_cursor]['state']);method_cursor+=1
     keys(answer)
    if i<len(spec['choices'])-1:
     if answer is None:emu.wait(lambda:view()==3);emu.press(8)
     emu.wait(lambda:view()==2);assert_state(read(),phases['menu'][spec['camps']+i+1]['state'])
   assert method_cursor==len(phases['method']);emu.wait(lambda:view()==5,frames=2000,step=4);assert_state(read(),phases['animated'][0]['state'],True);image=ROOT/'tests/results'/('river89-'+case['scenario']+'.png');emu.screenshot(image)
   emu.command(f'BREAK SET {marker}');emu.flash_guard_addresses=None;emu.command('SET_INPUT 0 8 1');emu.command('RUN_FRAMES 40')
   for _ in range(3000):
    if emu.command('GET_STATE')['paused']:break
    time.sleep(.002)
   else:raise AssertionError('result compaction did not stop')
   stopped=emu.command('RUN_STATUS');assert stopped['break_hit']and stopped['break_addr']==marker,('programming/SPM or missing result return',stopped);actual=read();assert_state(actual,phases['returned'][0]['state']);assert programs.active(emu,'journey',consumed=True);assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
   result=dict(scenario=case['scenario'],camp_days=spec['camps'],menu_states=len(phases['menu']),rejected_or_declined_choices=len(spec['choices'])-1,message=spec['message'],date=[actual.year,actual.month,actual.day],items=list(actual.items),survivors=actual.alive.bit_count(),rng=bytes(actual.random_state).hex(),source_numeric_inventory_rng_actor_cache_state_exact=True,no_state_injection_after_initial_checkpoint=True,programming_or_spm_hits=0,flash_bytes_unchanged=65536,eeprom_bytes_unchanged=2048,journey_resident=True);results.append(result);print(json.dumps(result),flush=True)
 suffix='-'+','.join(args.scenario)if args.scenario else'';report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),complete_histories=len(results),sd_input_files=['OREGON85.UZE'],cases=results,scope='Actual resident AVR menus, keyboard choices and joypad acknowledgment for original rare/rejected river histories. Initial crossing checkpoint only; full stored numeric/inventory/actor/cache/RNG states at every menu return, animated result and post-compaction. Flash/programming/SPM guards active throughout; presentation clocks/pixels and physical hardware excluded.');(ROOT/'tests/results'/('rare_rivers_emulator'+suffix+'.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
