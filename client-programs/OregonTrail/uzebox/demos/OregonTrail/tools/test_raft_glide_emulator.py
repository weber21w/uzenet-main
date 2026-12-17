#!/usr/bin/env python3
"""Actual AVR960 pixels/timing, plus labeled saved-state position boundaries."""
import argparse,ctypes as C,gzip,hashlib,json,re,subprocess,time
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed,party_from_original
from party_wire import Party,Raft
from raft_glide_oracle import ROOT

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--all-positions',action='store_true');args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['raft']
 names=('oregon_raft_view','oregon_raft','oregon_raft_glide_phase','oregon_raft_glide_start_field','oregon_raft_glide_field','oregon_raft_glide_terminal_field','bufferedKey','bufferedKeyShifted','work_state');syms={n:symbol(elf,n)for n in names};entry=marker=terminal=None
 for line in subprocess.check_output(['avr-objdump','-d',str(elf)],text=True).splitlines():
  m=re.match(r'\s*([0-9a-f]+):.*\bsts\s+0x([0-9A-F]+),\s*r(\d+)',line)
  if not m:continue
  pc,addr,reg=int(m[1],16),int(m[2],16),int(m[3])
  if addr==syms['oregon_raft_glide_phase']:
   if reg==1:assert entry is None;entry=pc//2
   else:assert marker is None;marker=(pc+4)//2
  if addr==syms['oregon_raft_glide_terminal_field']:assert terminal is None;terminal=(pc+4)//2
 assert all(v is not None for v in (entry,marker,terminal))
 fixture=ROOT/'tests/fixtures/raft_glide_original.json.gz';f=json.loads(gzip.decompress(fixture.read_bytes()));original=next(e for e in f['cases']if e['original']);vectors={e['start_position']:e for e in f['cases']if not e['original']and e['capture']=='raft-resume-stationary74'and e['tick']==225 and len(e['mutations'])==2};cases=[]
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
 with Emulator(args.emulator,rom)as emu:
  p=party_from_original(json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())['checkpoints']['the_dalles']['state']);p.sound=int(original['before']['scalars']['S']);seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);emu.press(8)
  read=lambda n,k:int.from_bytes(emu.read('SRAM',syms[n],k),'little');view=lambda:read('oregon_raft_view',1)
  emu.wait(lambda:programs.active(emu,'raft')and view()==1);emu.press(8);emu.wait(lambda:view()==3);emu.press(8);emu.wait(lambda:view()==10)
  emu.command('SET_INPUT 0 8 1');emu.run(1);emu.command('CLEAR_INPUT 0');emu.write('SRAM',syms['bufferedKeyShifted'],b'\x1c');emu.write('SRAM',syms['bufferedKey'],b'\x1c')
  seen209=False
  for _ in range(3000):
   if view()==5:
    r=Raft.from_buffer_copy(emu.read('SRAM',syms['oregon_raft'],C.sizeof(Raft)))
    if r.tick==226:break
    assert r.tick==209;seen209=True;emu.press(8)
   emu.run(8)
  else:raise AssertionError('missed landing not reached')
  assert seen209;emu.command(f'BREAK SET {entry}');emu.command('SET_INPUT 0 8 1')
  for _ in range(50):
   hit=stop(emu)
   if hit['break_hit']:break
  else:raise AssertionError('glide entry not reached')
  assert hit['break_addr']==entry;emu.command('CLEAR_INPUT 0');emu.command('BREAK CLEAR ALL')
  before=emu.read('SPIRAM',0,7680);assert hashlib.sha256(before).hexdigest()==original['before_hgr_sha256'];state=emu.read('SRAM',syms['work_state'],3);assert state[2]==original['variables']and state[0]&128 and state[1]&1
  party_before=emu.read('SRAM',programs.party['raft'],C.sizeof(Party));eeprom_before=emu.read('EEPROM',0,2048);flash_before=emu.read('FLASH',0,65536)
  guards={0xf030//2}|{p//2 for p in range(0xf000,0x10000,2)if flash_before[p:p+2]in(b'\xe8\x95',b'\xf8\x95')};emu.command('SAVESTATE SAVE 0')
  for initial in ([16]+[p for p in range(18)if p!=16]if args.all_positions else [16]):
   if initial!=16:emu.command('SAVESTATE LOAD 0')
   emu.command('BREAK CLEAR ALL');r=Raft.from_buffer_copy(emu.read('SRAM',syms['oregon_raft'],C.sizeof(Raft)));r.position=initial;emu.write('SRAM',syms['oregon_raft'],bytes(r));reference=original if initial==16 else vectors[initial];events=[]
   for address in guards|{marker,terminal}:emu.command(f'BREAK SET {address}')
   for _ in range(200):
    hit=stop(emu)
    if not hit['break_hit']:continue
    pc=hit['break_addr'];assert pc not in guards,('flash request/SPM during glide',hit)
    if pc==terminal:break
    assert pc==marker;phase=read('oregon_raft_glide_phase',1);want=reference['steps'][phase-1];raw=emu.read('SPIRAM',0,7680)
    if 'hgr'in want:assert raw.hex()==want['hgr']
    else:assert hashlib.sha256(raw).hexdigest()==want['hgr_sha256'],(initial,phase,'pixels')
    field=read('oregon_raft_glide_field',2);start=read('oregon_raft_glide_start_field',2);err=((field-start)&65535)-want['end']/17030;events.append(dict(position=initial+phase-1,elapsed_fields=(field-start)&65535,source_cycles=want['end'],error_fields=err));assert abs(err)<1.5,(initial,phase,'timing',events[-1]);assert emu.read('SRAM',programs.party['raft'],C.sizeof(Party))==party_before
    emu.command(f'BREAK CLEAR {marker}');step(emu);emu.command(f'BREAK SET {marker}')
   else:raise AssertionError('glide did not reach900')
   end=read('oregon_raft_glide_terminal_field',2);start=read('oregon_raft_glide_start_field',2);err=((end-start)&65535)-reference['terminal_cycles']/17030;assert abs(err)<1.5,(initial,'terminal timing',err);assert len(events)==len(reference['steps']);cases.append(dict(initial_position=initial,mutations=[]if initial==16 else ['HP at saved glide entry'],stages=events,terminal_error_fields=err));print(json.dumps(cases[-1]),flush=True)
  emu.command('BREAK CLEAR ALL');assert emu.read('EEPROM',0,2048)==eeprom_before and emu.read('FLASH',0,65536)==flash_before
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),unaltered_original_glide=1,labeled_position_boundaries=len(cases)-1,exact_glide_frames=sum(len(e['stages'])for e in cases),max_stage_error_fields=max(abs(s['error_fields'])for e in cases for s in e['stages']),max_terminal_error_fields=max(abs(e['terminal_error_fields'])for e in cases),flash_or_spm_hits=0,flash_and_eeprom_unchanged=True,full_party_rng_unchanged=True,cases=cases,scope='Production single-UZE AVR. Natural stationary path through226, plus optional labeled HP mutations restored from a complete emulator state at glide entry. Every original post-PUTP frame and960->900 gate is checked; loading/arrival after900 excluded.')
 (ROOT/'tests/results/raft_glide_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='cases'},indent=2))
if __name__=='__main__':main()
