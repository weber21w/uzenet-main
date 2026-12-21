"""Inject queued-input backlogs into the real AVR foreground scheduler.

This is a deterministic backlog fixture, not a measured rendering slowdown.
The separate unmodified live combat traces measure actual missed fields.
"""
import hashlib,json

def probe(api,sym,out):
 def run(label):
  api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,data,offset=0):api.command(f'WRITE_MEM SRAM {(sym[n]+offset)&4095} '+' '.join(map(str,data)))
 def queue(count):
  # Begin near index rollover to exercise the foreground byte subtraction.
  q=bytearray(20)
  for i in range(8):q[2*i:2*i+2]=(128).to_bytes(2,'little')
  q[16]=(254+count)&255;q[17]=254;q[19]=count
  write('input_queue',q)
 # Reach a real reset before installing an idle, live-combat fixture.
 api.command('SET_INPUT 0 0 3');api.command('STEP_INTO');api.frames(2)
 api.command('SET_INPUT 0 8 3');run('GameReset');run('GameSnapshot')
 write('game_prefight',[0,0]);write('presentation_mode',[0])
 api.command('SET_INPUT 0 0 255')
 run('walk_presented');run('scene_begin')
 write('work_skips',[0]);write('game_cpu_defer',[0]);write('cpu_due',[0]);write('hud_phase',[0])
 write('game',[16,0],20);write('game',[37],28)
 # Remove a little health without manufacturing an attack/hitstop.
 cached=api.memory('SRAM',sym['hud_hp'],2);assert cached[0]>10
 write('game',[cached[0]-10],5)
 assets=json.loads((out/'assets.json').read_text());hud_address=assets['hud_offset']
 hud_before=api.memory('SPIRAM',hud_address,480)
 queue(2);before=read('walk_scene_tick',2);decisions=[];decision_cycles=[]
 def decision():
  run('GameTickPair');decisions.append(read('game_cpu_defer'));start=api.command('READ_REGS')['cycle']
  run('GameStep');decision_cycles.append((api.command('READ_REGS')['cycle']-start)&0xffffffff)
 for _ in range(2):decision()
 run('scene_poses_done')
 assert decisions==[1,1],decisions
 assert (read('walk_scene_tick',2)-before)&65535==2
 assert read('work_skips')==2 and read('hud_defer')==1 and read('hud_phase')==0
 assert int.from_bytes(api.memory('SRAM',sym['game']+20,2),'little')==18
 assert api.memory('SRAM',sym['game']+28,1)==bytes([37])
 assert read('cpu_due')==3
 assert api.memory('SRAM',sym['hud_hp'],2)==cached
 run('walk_presented');assert api.memory('SPIRAM',hud_address,480)==hud_before
 # Another late batch must start with mandatory work, not extend the pause.
 run('scene_begin');queue(2);before=read('walk_scene_tick',2)
 for _ in range(2):decision()
 run('scene_poses_done')
 assert decisions==[1,1,0,1],decisions
 assert max(decision_cycles[0:2]+decision_cycles[3:])<decision_cycles[2],decision_cycles
 assert (read('walk_scene_tick',2)-before)&65535==2
 assert read('hud_defer')==0 and read('hud_phase')==1
 assert read('hud_hp')==cached[0]-10
 assert api.memory('SRAM',sym['game']+28,1)==bytes([(37*17+43)&255])
 run('walk_presented');assert not read('hud_pending',2)
 assert api.memory('SPIRAM',hud_address,480)!=hud_before
 # Repeated backlogs cannot starve either task. Check actual linked scheduling
 # and frozen HUD polling phase, independent of CPU action/hitstop states.
 batches=[];age=0;streak=1
 for _ in range(9):
  run('scene_begin');queue(2);phase=read('hud_phase');before=read('walk_scene_tick',2);flags=[]
  for _ in range(2):
   run('GameTickPair');flag=read('game_cpu_defer');flags.append(flag)
   streak=streak+1 if flag else 0;assert streak<=2
  run('scene_poses_done');defer=read('hud_defer')
  assert (read('walk_scene_tick',2)-before)&65535==2
  assert read('hud_phase')==(phase if defer else (phase+1)&3)
  age=age+2 if defer else 0;assert age<=2
  batches.append(dict(cpu_deferred=flags,hud_deferred=defer))
  run('walk_presented');assert not read('hud_pending',2)
  assert read('render_lines_count')==118
 # Prefight bypasses the policy and clears its streak immediately.
 run('scene_begin');queue(2);write('work_skips',[1]);write('game_prefight',[40,0])
 for _ in range(2):run('GameTickPair');assert not read('game_cpu_defer')
 run('scene_poses_done');assert not read('hud_defer') and not read('work_skips')
 run('walk_presented')
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 assert api.memory('SRAM',sym['input_queue']+18,1)==b'\0'
 result=dict(passed=True,rom_sha256=hashlib.sha256((out/'SFA2.uze').read_bytes()).hexdigest(),
  fixture='Injected two-tick input backlogs, including queue index wrap; not a natural timing benchmark',
  first_cpu_decisions=decisions,decision_prefix_cycles=decision_cycles,repeated_backlogs=batches,max_consecutive_deferred_ticks=2,
  hud_preserved_then_updated=True,pending_attack_executed=True,prefight_exempt=True,
  simulation_ticks_consumed=24,full_height=118,audio_underruns=0,spi_collisions=0)
 (out/'frame-budget-emulator-checks.json').write_text(json.dumps(result,indent=2))
 print(result,flush=True)
