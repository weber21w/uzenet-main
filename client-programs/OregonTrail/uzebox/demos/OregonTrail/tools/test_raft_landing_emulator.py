#!/usr/bin/env python3
"""Follow normal and missed paths into900 and compare final pictures/gates."""
import argparse,ctypes as C,gzip,hashlib,json,re,subprocess,time
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed,party_from_original
from party_wire import Party,Raft
from raft_landing_oracle import ROOT

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['raft'];names=('oregon_raft_view','oregon_raft','oregon_raft_presented','oregon_raft_landing_start_field','oregon_raft_landing_draw_field','oregon_raft_landing_gate_field','bufferedKey','bufferedKeyShifted');s={n:symbol(elf,n)for n in names};markers={}
 for line in subprocess.check_output(['avr-objdump','-d',str(elf)],text=True).splitlines():
  m=re.match(r'\s*([0-9a-f]+):.*\bsts\s+0x([0-9A-F]+),\s*r(\d+)',line)
  if m:
   pc,addr=int(m[1],16),int(m[2],16)
   for key in ('start','draw','gate'):
    if addr==s['oregon_raft_landing_'+key+'_field']:assert key not in markers;markers[key]=(pc if key=='start'else pc+4)//2
 assert len(markers)==3
 fixture=ROOT/'tests/fixtures/raft_landing_original.json.gz';f=json.loads(gzip.decompress(fixture.read_bytes()));cases=[]
 def stop(emu,frames=8):
  emu.command(f'RUN_FRAMES {frames}')
  for _ in range(2000):
   if emu.command('GET_STATE')['paused']:return emu.command('RUN_STATUS')
   time.sleep(.002)
  raise AssertionError('debugger did not pause')
 def step(emu):
  emu.command('STEP_INTO')
  for _ in range(1000):
   if emu.command('GET_STATE')['paused']:return
   time.sleep(.001)
  raise AssertionError('debugger did not step')
 for kind in ('normal','missed'):
  e=next(e for e in f['cases']if e['original']and e['kind']==kind)
  with Emulator(args.emulator,rom)as emu:
   p=party_from_original(json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())['checkpoints']['the_dalles']['state']);p.sound=int(e['before']['scalars']['S']);seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);emu.press(8)
   read=lambda n,k:int.from_bytes(emu.read('SRAM',s[n],k),'little');view=lambda:read('oregon_raft_view',1)
   emu.wait(lambda:programs.active(emu,'raft')and view()==1);emu.press(8);emu.wait(lambda:view()==3);emu.press(8);emu.wait(lambda:view()==10)
   emu.command('SET_INPUT 0 8 1');emu.run(1);emu.command('CLEAR_INPUT 0');emu.write('SRAM',s['bufferedKeyShifted'],b'\x1c');emu.write('SRAM',s['bufferedKey'],b'\x1c')
   sent=False;dialogs=[];frames=8
   # Guard the900 entry while only normal controller input advances the game.
   emu.command(f'BREAK SET {markers["start"]}')
   for _ in range(5000):
    hit=stop(emu,frames)
    if hit['break_hit']:break
    r=Raft.from_buffer_copy(emu.read('SRAM',s['oregon_raft_presented'],C.sizeof(Raft)))
    if kind=='normal'and r.tick>=204:frames=2
    if kind=='normal'and r.tick>=205 and not sent:
     assert r.tick==205;emu.write('SRAM',s['bufferedKeyShifted'],b'\x1c');emu.write('SRAM',s['bufferedKey'],b'\x1c');sent=True
    if view()==5:
     live=Raft.from_buffer_copy(emu.read('SRAM',s['oregon_raft'],C.sizeof(Raft)));assert kind=='missed'and live.tick in(209,226);dialogs.append(live.tick);emu.command('SET_INPUT 0 8 1')
   else:raise AssertionError('900 entry not reached')
   assert hit['break_addr']==markers['start'];emu.command('CLEAR_INPUT 0')
   live=Raft.from_buffer_copy(emu.read('SRAM',s['oregon_raft'],C.sizeof(Raft)));assert live.tick==e['tick']and live.position==17
   before=emu.read('SPIRAM',0,7680);assert before.hex()==e['before_hgr'],(kind,'river before900');party=emu.read('SRAM',programs.party['raft'],C.sizeof(Party));p0=Party.from_buffer_copy(party)
   assert list(p0.items)==e['before']['arrays']['I']['values'][2:9]and bytes(p0.random_state).hex()==e['before']['random_state'],(kind,'source inventory/RNG')
   flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048);guards={0xf030//2}|{a//2 for a in range(0xf000,0x10000,2)if flash[a:a+2]in(b'\xe8\x95',b'\xf8\x95')}
   emu.command('BREAK CLEAR ALL');step(emu)
   for address in guards|{markers['draw'],markers['gate']}:emu.command(f'BREAK SET {address}')
   observed={}
   for _ in range(20):
    hit=stop(emu)
    if not hit['break_hit']:continue
    pc=hit['break_addr'];assert pc not in guards,('flash request/SPM inside900',hit);key='draw'if pc==markers['draw']else'gate';assert pc==markers[key]
    assert emu.read('SPIRAM',0,7680).hex()==e['after_hgr'],(kind,key,'pixels');assert emu.read('SRAM',programs.party['raft'],C.sizeof(Party))==party,(kind,key,'party changed')
    now=read('oregon_raft_landing_'+key+'_field',2);start=read('oregon_raft_landing_start_field',2);expected=e['draw_end']if key=='draw'else e['disk_gate'];error=((now-start)&65535)-expected/17030;assert abs(error)<1.5,(kind,key,error);observed[key]=dict(elapsed_fields=(now-start)&65535,source_cycles=expected,error_fields=error)
    if key=='gate':break
    emu.command(f'BREAK CLEAR {pc}');step(emu)
   else:raise AssertionError('900 final gate did not complete')
   assert set(observed)=={'draw','gate'};assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom;emu.command('BREAK CLEAR ALL')
   cases.append(dict(kind=kind,tick=e['tick'],later_state_or_rng_injections=0,steered_at205=sent,acknowledged_dialogs=dialogs,changed_hgr_bytes=sum(a!=b for a,b in zip(before,bytes.fromhex(e['after_hgr']))),source_inventory_rng_match=True,full_party_unchanged=True,flash_and_eeprom_unchanged=True,phases=observed));print(json.dumps(cases[-1]),flush=True)
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),independent_paths=len(cases),exact_final_frames=len(cases),max_phase_error_fields=max(abs(v['error_fields'])for c in cases for v in c['phases'].values()),flash_or_spm_hits=0,cases=cases,scope='Actual single-UZE AVR from initial The Dalles seed and controller inputs only, through206 normal and226 missed entry. Final HGR, whole-party stability and pre-disk timing checked; loading/WIN work after33000 excluded.')
 (ROOT/'tests/results/raft_landing_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
