#!/usr/bin/env python3
"""Stop actual AVR drawing stages and guard SPI against active HGR entry."""
import argparse,ctypes as C,gzip,hashlib,json,re,subprocess,time
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed,party_from_original
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--all',action='store_true');ap.add_argument('--stationary',action='store_true');ap.add_argument('--missed',action='store_true');args=ap.parse_args();args.stationary|=args.missed;rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['raft']
 names=('oregon_raft_view','oregon_raft_progress_busy','oregon_raft_progress_phase','oregon_raft_progress_field','oregon_raft_progress_cycles','oregon_raft_progress_late','oregon_raft_loss_end_field','oregon_raft_dialog_ready_field','oregon_raft_dialog_overruns','oregon_raft_loss_start_field','oregon_raft_loss_tick','bufferedKey','bufferedKeyShifted','oregon_raft_resume_accepted_field','oregon_raft_resume_restored_field');s={n:symbol(elf,n)for n in names}
 nm={v[2]:int(v[0],16)for line in subprocess.check_output(['avr-nm',str(elf)],text=True).splitlines()if len(v:=line.split())==3};guard=nm['sub_video_mode_a2hgr']//2
 stores=[]
 for line in subprocess.check_output(['avr-objdump','-d',str(elf)],text=True).splitlines():
  m=re.match(r'\s*([0-9a-f]+):.*\bsts\s+0x([0-9A-F]+),\s*r(\d+)',line)
  if m and int(m[2],16)==s['oregon_raft_progress_phase'] and m[3]!='1':stores.append((int(m[1],16)+4)//2)
 assert len(stores)==1,stores;marker=stores[0]
 fixture=ROOT/'tests/fixtures/raft_progress_original.json.gz';f=json.loads(gzip.decompress(fixture.read_bytes()));capture='raft-dialog-stationary79' if args.stationary else 'raft-dialog79';entries={e['tick']:e for e in f['cases']if e['original'] and e['capture']==capture};last_tick=max(entries) if args.all or args.stationary else min(entries);observed=[];batches=[];active=None;guard_checks=0;guard_armed=True;completed=set();phase_counts={};armed_batches=0;ready_checks=[];early_missed_sent=False;missed_previous_accept=0
 loss_data=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_loss_original.json.gz').read_bytes()));loss_capture='raft-resume-stationary74' if args.stationary else 'raft-resume74';loss_expected={e['tick']:e for e in loss_data['original']if e['capture']==loss_capture}
 if args.missed:
  missed=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_missed_original.json.gz').read_bytes()));e=next(e for e in missed['cases']if e['original']);offset=e['roll_cycles']-10835
  entries[226]=dict(before=e['before'],events=[dict(v, start=v['start']-offset,end=v['end']-offset)for v in e['events']]);loss_expected[226]=dict(phase_cycles=[0,offset]);last_tick=226
 with Emulator(args.emulator,rom)as emu:
  p=party_from_original(json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())['checkpoints']['the_dalles']['state']);p.sound=int(entries[min(entries)]['before']['scalars']['S']);seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);emu.press(8)
  read=lambda n,k:int.from_bytes(emu.read('SRAM',s[n],k),'little');view=lambda:read('oregon_raft_view',1)
  emu.wait(lambda:programs.active(emu,'raft') and view()==1);emu.press(8);emu.wait(lambda:view()==3);emu.press(8);emu.wait(lambda:view()==10)
  if args.stationary:
   emu.command('SET_INPUT 0 8 1');emu.run(1);emu.command('CLEAR_INPUT 0');emu.write('SRAM',s['bufferedKeyShifted'],b'\x1c');emu.write('SRAM',s['bufferedKey'],b'\x1c')
  else:emu.press(8)
  emu.command(f'BREAK SET {guard}');emu.command(f'BREAK SET {marker}');emu.command(f'WATCH SET 0 SRAM W {s["oregon_raft_progress_busy"]}')
  for iteration in range(20000):
   emu.command('RUN_FRAMES 8')
   for _ in range(2000):
    if emu.command('GET_STATE')['paused']:break
    time.sleep(.005)
   else:raise AssertionError('debugger run did not stop')
   stop=emu.command('RUN_STATUS');watch=emu.command('WATCH HIT CLEAR');regs=emu.command('READ_REGS')
   if iteration%100==0:print(json.dumps(dict(iteration=iteration,view=view(),pc=regs['pc'],phase=read('oregon_raft_progress_phase',1))),flush=True)
   if watch['hit']:
    if watch['value']:
     assert active is None;active=regs['cycle'];armed_batches+=1;emu.command(f'BREAK SET {guard}');guard_armed=True
    else:
     assert active is not None;batches.append((regs['cycle']-active)&0xffffffff);active=None;emu.command(f'BREAK CLEAR {guard}');guard_armed=False
   if stop['break_hit'] and stop['break_addr']==guard:
    guard_checks+=1;assert not read('oregon_raft_progress_busy',1),('SPI drawing overlaps HGR fetch',regs,watch)
    emu.command(f'BREAK CLEAR {guard}');guard_armed=False
   if stop['break_hit'] and stop['break_addr']==marker:
    tick=read('oregon_raft_loss_tick',2);phase=read('oregon_raft_progress_phase',1);assert phase==phase_counts.get(tick,0)+1,(tick,phase,phase_counts);phase_counts[tick]=phase;want=entries[tick]['events'][phase-1];raw=emu.read('SPIRAM',0,7680);assert raw.hex()==want['hgr'],('stage pixels',phase)
    field=read('oregon_raft_progress_field',2);start=read('oregon_raft_loss_end_field',2);error=((field-start)&65535)-want['end']/17030
    observed.append(dict(tick=tick,phase=phase,field=field,source_cycles=want['end'],error_fields=error,batch_cycles=batches[-1]));print(json.dumps(observed[-1]),flush=True)
    if args.missed and tick==226 and phase==1:
     missed_previous_accept=read('oregon_raft_resume_accepted_field',2);emu.write('SRAM',s['bufferedKey'],b' ');emu.write('SRAM',s['bufferedKeyShifted'],b' ');emu.command('SET_INPUT 0 8 1');early_missed_sent=True
   if view()==5:
    tick=read('oregon_raft_loss_tick',2);assert phase_counts[tick]==len(entries[tick]['events']);completed.add(tick)
    ready=read('oregon_raft_dialog_ready_field',2);start=read('oregon_raft_loss_start_field',2);original=loss_expected[tick]['phase_cycles'][1]+entries[tick]['events'][-1]['end']+14;error=((ready-start)&65535)-original/17030
    assert abs(error)<1.5,(tick,'SPACE ready gate',error);ready_checks.append(dict(tick=tick,error_fields=error))
    if tick==last_tick:break
    emu.press(8)
   if stop['break_hit'] or watch['hit']:
    if stop['break_hit']:emu.command(f'BREAK CLEAR {stop["break_addr"]}')
    emu.command('STEP_INTO')
    for _ in range(1000):
     if emu.command('GET_STATE')['paused']:break
     time.sleep(.001)
    else:raise AssertionError('debugger did not step past stop')
    if stop['break_hit'] and (stop['break_addr']==marker or guard_armed):emu.command(f'BREAK SET {stop["break_addr"]}')
  else:raise AssertionError(('progress did not finish',len(observed),view()))
  assert completed=={tick for tick in entries if tick<=last_tick};assert not read('oregon_raft_dialog_overruns',2)
  late=read('oregon_raft_progress_late',2)
  emu.command('BREAK CLEAR ALL');emu.command('WATCH CLEAR ALL')
  restore_check=None
  if args.missed:
   emu.command('CLEAR_INPUT 0');emu.run(8);assert early_missed_sent and view()==5 and read('oregon_raft_resume_accepted_field',2)==missed_previous_accept,'early missed-landing acknowledgment escaped the gate'
   flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048);emu.press(8);emu.wait(lambda:view()==13,step=1,frames=30)
   accepted=read('oregon_raft_resume_accepted_field',2);restored=read('oregon_raft_resume_restored_field',2);original=next(e for e in missed['cases']if e['original'])['restore_cycles'];error=((restored-accepted)&65535)-original/17030
   assert abs(error)<1.5,('missed restore',error);assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
   restore_check=dict(source_cycles=original,elapsed_fields=(restored-accepted)&65535,error_fields=error,flash_and_eeprom_unchanged=True,early_keyboard_and_joypad_ack_discarded=True)
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),missed_fixture_sha256=hashlib.sha256((ROOT/'tests/fixtures/raft_missed_original.json.gz').read_bytes()).hexdigest() if args.missed else None,missed_original_capture='raft-progress-stationary81' if args.missed else None,original_capture=capture,completed_dialogs=sorted(completed),exact_intermediate_framebuffers=len(observed),hgr_entry_guard_checks=guard_checks,guarded_drawing_batches=armed_batches,max_drawing_batch_avr_cycles=max(batches),batch_reservation_avr_cycles=72800,progress_late=late,input_ready_checks=ready_checks,missed_restore_check=restore_check,max_stage_error_fields=max(abs(x['error_fields'])for x in observed),stages=observed,scope='Actual production AVR stage pixels/timing with watchpoints; no state injection beyond initial The Dalles party. HGR entry asserts that the new foreground SPI drawing batch has finished. Stage updates are bounded batches, not per-scanline Apple rendering.')
 assert max(batches)<72800 and report['max_stage_error_fields']<2
 (ROOT/('tests/results/raft_progress_missed_emulator.json' if args.missed else 'tests/results/raft_progress_stationary_emulator.json' if args.stationary else 'tests/results/raft_progress_all_emulator.json' if args.all else 'tests/results/raft_progress_emulator.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='stages'},indent=2))
if __name__=='__main__':main()
