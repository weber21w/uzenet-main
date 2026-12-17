#!/usr/bin/env python3
"""Compare the release's continuous unsteered raft with original work bodies.

Only the initial The Dalles party is seeded. Further input acknowledges dialogs;
no later game, RNG, graphics metadata or timing state is injected.
"""
import argparse,ctypes as C,gzip,hashlib,json
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed,party_from_original
from party_wire import Raft
from raft_graphics_work_host import raft_from_variables
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--stationary',action='store_true');ap.add_argument('--resume-input-probe',action='store_true');ap.add_argument('--dialog-input-probe',action='store_true');args=ap.parse_args();assert sum((args.stationary,args.resume_input_probe,args.dialog_input_probe))<=1
 rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['raft']
 names=('oregon_raft_view','oregon_raft_presented','oregon_raft_tick_field','oregon_raft_body_cycles','oregon_raft_graphics_cycles','oregon_raft_overruns','oregon_raft_phase_overruns','oregon_raft_graphics_clock_error','oregon_raft_resume_accepted_field','oregon_raft_resume_restored_field','oregon_raft_resume_compacted_field','oregon_raft_resume_next_field','oregon_raft_resume_cycles','oregon_raft_resume_graphics_cycles','oregon_raft_resume_overruns','oregon_raft_resume_tick','steering_latch','bufferedKey','bufferedKeyShifted','oregon_raft_loss_start_field','oregon_raft_loss_roll_field','oregon_raft_loss_player_field','oregon_raft_loss_end_field','oregon_raft_loss_tick','oregon_raft_loss_overruns','oregon_raft_loss_roll_cycles','oregon_raft_loss_lead_cycles','oregon_raft_dialog_ready_field','oregon_raft_dialog_overruns','oregon_raft_dialog_cycles','__bss_end')
 syms={n:symbol(elf,n) for n in names};fixture=ROOT/'tests/fixtures/raft_work_original.json.gz';f=json.loads(gzip.decompress(fixture.read_bytes()));scenario=next(s for s in f['continuous'] if s['capture']==('raft-work-probe70' if args.stationary else 'raft-work-drift70'));entries=scenario['entries'];observed=[];collisions=0;last=0;dialog=False;resumes=[];seen_resume=0;probe_sent=False;probe_preserved=False
 resume_fixture=ROOT/'tests/fixtures/raft_resume_original.json.gz';rf=json.loads(gzip.decompress(resume_fixture.read_bytes()));resume_capture='raft-resume-stationary74' if args.stationary else 'raft-resume74';resume_expected={e['tick']:e for e in rf['original'] if e['capture']==resume_capture};stop_tick=17 if args.resume_input_probe or args.dialog_input_probe else len(entries)
 loss_fixture=ROOT/'tests/fixtures/raft_loss_original.json.gz';lf=json.loads(gzip.decompress(loss_fixture.read_bytes()));loss_expected={e['tick']:e for e in lf['original']if e['capture']==resume_capture};losses=[];seen_loss=0
 dialog_fixture=ROOT/'tests/fixtures/raft_dialog_original.json.gz';df=json.loads(gzip.decompress(dialog_fixture.read_bytes()));dialog_capture='raft-dialog-stationary79' if args.stationary else 'raft-dialog79';dialog_expected={e['tick']:e for e in df['original'] if e['capture']==dialog_capture};dialogs=[];seen_dialog=0;early_sent=False;early_discarded=False
 pixel_fixture=ROOT/'tests/fixtures/raft_dialog_pixels_original.json.gz';pf=json.loads(gzip.decompress(pixel_fixture.read_bytes()));pixel_expected={e['tick']:bytes.fromhex(e['after_hgr']) for e in pf['cases'] if e['capture']==dialog_capture};pixel_checks=0
 with Emulator(args.emulator,rom) as emu:
  p=party_from_original(json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())['checkpoints']['the_dalles']['state'])
  p.sound=int(entries[0]['before']['scalars']['S']);seed(emu,p)
  emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);emu.press(8)
  view=lambda:emu.read('SRAM',syms['oregon_raft_view'],1)[0]
  emu.wait(lambda:programs.active(emu,'raft') and view()==1);emu.press(8)
  emu.wait(lambda:view()==3);emu.press(8);emu.wait(lambda:view()==10)
  guard_start=syms['__bss_end'];guard_end=emu.command('READ_REGS')['sp']-64;assert guard_end>guard_start+128
  emu.write('SRAM',guard_start,b'\xa5'*(guard_end-guard_start))
  if args.stationary:
   # Close the final instruction page, then press DOWN before the first1090
   # sample. This is driver input, not a game-state or timing injection.
   emu.command('SET_INPUT 0 8 1');emu.run(1);emu.command('CLEAR_INPUT 0')
   emu.write('SRAM',syms['bufferedKeyShifted'],b'\x1c');emu.write('SRAM',syms['bufferedKey'],b'\x1c')
  else:emu.press(8)
  read=lambda n,count:int.from_bytes(emu.read('SRAM',syms[n],count),'little')
  for frame in range(16000):
   r=Raft.from_buffer_copy(emu.read('SRAM',syms['oregon_raft_presented'],C.sizeof(Raft)))
   if r.tick!=last:
    assert r.tick==last+1,(last,r.tick);e=entries[r.tick-1];expected=raft_from_variables(e['after'],e['after_dpb'])
    for name,_ in Raft._fields_:
     if name in ('visible',):continue
     a=getattr(r,name);b=getattr(expected,name)
     assert (bytes(a)==bytes(b) if isinstance(a,C.Array) else a==b),(r.tick,name,str(a),str(b))
    graphics=read('oregon_raft_graphics_cycles',4);body=read('oregon_raft_body_cycles',4)
    assert graphics==e['graphics_cycles'],(r.tick,'exact numeric graphics clocks',graphics,e['graphics_cycles'])
    assert abs(body-e['cycles_to_1170'])/17030<.5,(r.tick,'body',body,e['cycles_to_1170'])
    observed.append(dict(tick=r.tick,field=read('oregon_raft_tick_field',2),native_body_cycles=body,original_body_cycles=e['cycles_to_1170'],graphics_cycles=graphics,collision=r.collision))
    last=r.tick
    if last==1 or last%25==0:print(json.dumps(dict(tick=last,elapsed_fields=frame*2,collision=r.collision)),flush=True)
    if r.collision:collisions+=1
    if last==stop_tick:break
   loss_tick=read('oregon_raft_loss_tick',2);loss_end=read('oregon_raft_loss_end_field',2)
   if loss_end and loss_tick!=seen_loss:
    le=loss_expected[loss_tick];start=read('oregon_raft_loss_start_field',2);roll=read('oregon_raft_loss_roll_field',2);audio=read('oregon_raft_loss_player_field',2);cycles=read('oregon_raft_loss_roll_cycles',4);lead=read('oregon_raft_loss_lead_cycles',4)
    phase_fields=[(roll-start)&65535,(audio-start)&65535,(loss_end-start)&65535];expected_cycles=[le['phase_cycles'][0],le['notes'][0]['start'],le['phase_cycles'][1]];errs=[v-c/17030 for v,c in zip(phase_fields,expected_cycles)]
    assert abs(cycles-le['phase_cycles'][0])/17030<.1,(loss_tick,'rolling estimate',cycles,le['phase_cycles'][0]);assert lead==le['notes'][0]['start']-le['phase_cycles'][0],(loss_tick,'player setup',lead)
    assert max(map(abs,errs))<1.5,(loss_tick,'loss/player phases',errs)
    losses.append(dict(tick=loss_tick,phase_fields=phase_fields,original_phase_cycles=expected_cycles,phase_errors_fields=errs));seen_loss=loss_tick;print(json.dumps(dict(loss_tick=loss_tick,phase_fields=phase_fields,max_phase_error_fields=max(map(abs,errs)))),flush=True)
   if args.dialog_input_probe and view()==15 and not early_sent:
    # A keyboard SPACE and joypad START before the original first poll must
    # both expire. These writes emulate keyboard-driver bytes, not game state.
    emu.write('SRAM',syms['bufferedKeyShifted'],b' ');emu.write('SRAM',syms['bufferedKey'],b' ')
    emu.press(8);early_sent=True
   ready=read('oregon_raft_dialog_ready_field',2)
   if ready and loss_tick!=seen_dialog:
    actual=emu.read('SPIRAM',0,7680);assert actual==pixel_expected[loss_tick],(loss_tick,'ready dialog framebuffer',sum(a!=b for a,b in zip(actual,pixel_expected[loss_tick])))
    pixel_checks+=1
    if args.resume_input_probe:emu.screenshot(ROOT/'tests/results/raft_collision_dialog.png')
    de=dialog_expected[loss_tick];start=read('oregon_raft_loss_start_field',2);le=loss_expected[loss_tick];cycles=read('oregon_raft_dialog_cycles',4)
    assert abs(cycles-de['phase_cycles'][-1])/17030<.1,(loss_tick,'dialog estimate',cycles,de['phase_cycles'][-1])
    elapsed=(ready-start)&65535;wanted=le['phase_cycles'][1]+de['phase_cycles'][-1];error=elapsed-wanted/17030
    assert abs(error)<1.5,(loss_tick,'first input poll',elapsed,wanted,error)
    dialogs.append(dict(tick=loss_tick,ready_fields=elapsed,original_cycles=wanted,error_fields=error,dialog_cycles=cycles));seen_dialog=loss_tick
    if args.dialog_input_probe:
     assert early_sent and view()==5 and not read('oregon_raft_resume_accepted_field',2)
     emu.run(8)
     assert view()==5 and not read('oregon_raft_resume_accepted_field',2),'early acknowledgment escaped the gate'
     early_discarded=True
    print(json.dumps(dict(dialog_tick=loss_tick,ready_fields=elapsed,error_fields=error)),flush=True)
   resume_tick=read('oregon_raft_resume_tick',2);next_field=read('oregon_raft_resume_next_field',2)
   if args.resume_input_probe and resume_tick==16 and not next_field and not probe_sent:
    emu.write('SRAM',syms['bufferedKeyShifted'],b'\x1a');emu.write('SRAM',syms['bufferedKey'],b'\x1a');emu.run(2)
    assert read('steering_latch',1)==255,'post-acknowledgment arrow was not latched';probe_sent=True
   if next_field and resume_tick!=seen_resume:
    expected_resume=resume_expected[resume_tick];accepted=read('oregon_raft_resume_accepted_field',2)
    phase_fields=[(read(n,2)-accepted)&65535 for n in ('oregon_raft_resume_restored_field','oregon_raft_resume_compacted_field','oregon_raft_resume_next_field')]
    errors=[actual-original/17030 for actual,original in zip(phase_fields,expected_resume['phase_cycles'])]
    cycles=read('oregon_raft_resume_cycles',4);graphics=read('oregon_raft_resume_graphics_cycles',4)
    assert graphics==expected_resume['graphics_cycles'],(resume_tick,'resume numeric graphics clocks',graphics,expected_resume['graphics_cycles'])
    assert abs(cycles-expected_resume['phase_cycles'][2])/17030<.15,(resume_tick,'resume estimate',cycles,expected_resume['phase_cycles'])
    assert max(map(abs,errors))<1.5,(resume_tick,'resume phase',errors)
    resumes.append(dict(tick=resume_tick,phase_fields=phase_fields,original_phase_cycles=expected_resume['phase_cycles'],phase_errors_fields=errors,native_cycles=cycles,original_cycles=expected_resume['phase_cycles'][2],graphics_cycles=graphics))
    if args.resume_input_probe:
     assert probe_sent and read('steering_latch',1)==255,'resume discarded the queued arrow';probe_preserved=True
    seen_resume=resume_tick;print(json.dumps(dict(resume_tick=resume_tick,phase_fields=phase_fields,max_phase_error_fields=max(map(abs,errors)))),flush=True)
   if view()==5 and not dialog:emu.press(8);dialog=True
   elif view()!=5:dialog=False
   emu.run(2)
  else:raise AssertionError(('continuous raft timed out',last,view()))
  if args.stationary:
   # Continue naturally into950 after the last ordinary body. No new party,
   # RNG or framebuffer state is injected for this terminal dialog either.
   emu.wait(lambda:view()==5,step=1,frames=160)
   assert emu.read('SPIRAM',0,7680)==pixel_expected[226],'missed-landing framebuffer'
   pixel_checks+=1
  assert read('oregon_raft_graphics_clock_error',1)==0
  body_overruns=read('oregon_raft_overruns',2);phase_overruns=read('oregon_raft_phase_overruns',2)
  assert not body_overruns,body_overruns
  resume_overruns=read('oregon_raft_resume_overruns',2);assert not resume_overruns,resume_overruns
  assert len(resumes)==(1 if args.stationary or args.resume_input_probe or args.dialog_input_probe else 12),len(resumes)
  if args.resume_input_probe:assert probe_preserved
  assert len(losses)==(1 if args.stationary or args.resume_input_probe or args.dialog_input_probe else 12),len(losses)
  assert len(dialogs)==len(losses)
  assert pixel_checks==len(dialogs)+int(args.stationary)
  dialog_overruns=read('oregon_raft_dialog_overruns',2);assert not dialog_overruns,dialog_overruns
  if args.dialog_input_probe:assert early_discarded
  loss_overruns=read('oregon_raft_loss_overruns',2);assert not loss_overruns
  guard=emu.read('SRAM',guard_start,guard_end-guard_start);stack_margin=next((i for i,v in enumerate(guard)if v!=165),len(guard));assert stack_margin>=128,('stack margin',stack_margin)
 intervals=[]
 for prev,now in zip(observed,observed[1:]):
  if prev['collision']:continue
  actual=(now['field']-prev['field'])&65535;original=(now['original_body_cycles']+6622)/17030
  intervals.append(dict(tick=now['tick'],actual_fields=actual,original_fields=original,error_fields=actual-original))
 assert max(abs(v['error_fields']) for v in intervals)<1.5
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),source_fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),sd_input_files=['OREGON85.UZE'],source_capture=scenario['capture'],resume_fixture_sha256=hashlib.sha256(resume_fixture.read_bytes()).hexdigest(),resume_overruns=resume_overruns,resumes=resumes,losses=losses,dialogs=dialogs,exact_dialog_hgr_checks=pixel_checks,dialog_pixel_fixture_sha256=hashlib.sha256(pixel_fixture.read_bytes()).hexdigest(),dialog_overruns=dialog_overruns,early_acknowledgment_discarded=early_discarded,dialog_fixture_sha256=hashlib.sha256(dialog_fixture.read_bytes()).hexdigest(),loss_overruns=loss_overruns,minimum_untouched_stack_margin_bytes=stack_margin,loss_fixture_sha256=hashlib.sha256(loss_fixture.read_bytes()).hexdigest(),queued_arrow_preserved=probe_preserved,blocked_arrow_probe=args.resume_input_probe,initial_sound=p.sound,ticks=last,collisions=collisions,later_state_or_rng_injections=0,exact_graphics_clocks=True,body_budget_overruns=body_overruns,graphics_phase_overruns=phase_overruns,max_body_error_fields=max(abs(v['native_body_cycles']-v['original_body_cycles'])/17030 for v in observed),max_quantized_interval_error_fields=max(abs(v['error_fields']) for v in intervals),interval_fields=sorted(set(v['actual_fields'] for v in intervals)),bodies=observed,scope='Production AVR continuous raft motion/rocks/signs/trail/collisions and graphics clocks against original captures, including collision first-poll gates and accepted-input resume phases. BASIC/restore work is calibrated; arbitrary heap GC and per-field input/pixels remain unproven. Optional arrow probe is blocked by the source HP=0 rule.')
 (ROOT/('tests/results/raft_dialog_input_emulator.json' if args.dialog_input_probe else 'tests/results/raft_resume_input_emulator.json' if args.resume_input_probe else 'tests/results/raft_stationary_work_emulator.json' if args.stationary else 'tests/results/raft_work_emulator.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='bodies'},indent=2))
if __name__=='__main__':main()
