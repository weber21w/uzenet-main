"""Replay TAS gameplay, treasure results and route inputs against AVR instructions.

Inputs are injected at MonstersTick's ABI boundary to avoid controller pipeline
latency. Health and generator clocks receive captured video-frame intervals;
other scheduling still compares logical updates. Initial inventory and clock
phase are normalized once. Independently captured NMI order splits clock
decrements around the health check/reset. Route inputs have no room-entry edits.
"""
import argparse, hashlib, json, shutil, socket, struct, subprocess, time
import check_emulator
import tas_checkpoint
from check_emulator import Api, ROOT, OUT
from tas_clock_timing import load_clock_timing,replay_clock_inputs,replay_queue_inputs

def check_wall_wrap_regression(trace,ram):
 samples={t['tick']:t for t in trace}
 # Queue/free-list/scan state immediately following both seam removals,
 # the previously divergent actor update, and the subsequent scan NMI.
 for tick in (2538,2550,2554,2561):
  native=samples[tick]['before_work']['nes_scan']
  original=ram[tick*2048:(tick+1)*2048]
  if any(native[a]!=original[a] for a in (0x65,0x6e,0x6f,0x75,0x85,0x86)):return False
 return True

def supported_actor_kind(kind):
 """Keep the subset used by the existing independent NMI capture.

 Lobbers and their generators now execute natively, but that capture did
 not count them as action boundaries. Spatial audits include them.
 """
 return kind in (3,18,19,20,22,24,25,26) or 28<=kind<=36 or 40<=kind<=42

def main():
 global OUT
 p=argparse.ArgumentParser();p.add_argument('--profile-stages',action='store_true');p.add_argument('--allow-frame-overruns',action='store_true',help='Report timing misses without failing gameplay comparison');p.add_argument('--ticks',type=int,default=600);p.add_argument('--trace-actors',action='store_true');p.add_argument('--trace-actors-from',type=int,help='Capture actor state starting at this one-based update');p.add_argument('--check-actor-kinds',action='store_true');p.add_argument('--work-limit',type=int);p.add_argument('--firmware-dir');p.add_argument('--debug-update',type=int);p.add_argument('--stop-actor-difference',action='store_true');p.add_argument('--output-dir',default='build/tas',help='Isolated replay artifacts; reference capture remains in build/tas');p.add_argument('--resume-checkpoint');p.add_argument('--allow-checkpoint-migration',action='store_true');p.add_argument('--checkpoint-dir',help='Save provisional checkpoints at matched room arrivals');args=p.parse_args()
 out=ROOT/args.output_dir;out.mkdir(parents=True,exist_ok=True)
 if args.check_actor_kinds or args.stop_actor_difference:args.trace_actors=True
 if args.firmware_dir:OUT=ROOT/args.firmware_dir;check_emulator.OUT=OUT
 firmware_symbols={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 assert firmware_symbols.get('gauntlet_tas_compat')==1, 'TAS replay requires a build made with TAS_COMPAT=1; normal gameplay deliberately differs for documented ROM bugs'
 assert (ROOT/'build/tas/done.txt').exists(), 'Complete the reference capture first'
 rows=[json.loads(s) for s in (ROOT/'build/tas/reference.jsonl').read_text().splitlines()]
 clock_timing=load_clock_timing(rows)
 scan_nmis={}
 for line in (ROOT/'build/tas/scan-nmis/events.jsonl').read_text().splitlines():
  event=json.loads(line)
  # An interrupt can preempt the first instruction after RTS before the
  # Lua scan-end hook fires. That NMI belongs after the completed scan.
  if event['interrupted_pc']==0xc4d5:continue
  scan_nmis.setdefault(event['tick'],[]).append(event)
 scan_coverage=json.loads((ROOT/'build/tas/scan-nmis/coverage.json').read_text())['through_tick']
 assert args.ticks<=scan_coverage, 'Extend the independent scan-NMI capture before extending this replay'

 ram=(ROOT/'build/tas/reference.ram').read_bytes()
 reference_hash=hashlib.sha256(ram).hexdigest()
 checkpoint=None
 if args.resume_checkpoint:
  checkpoint,checkpoint_spi=tas_checkpoint.validate(ROOT/args.resume_checkpoint,OUT,reference_hash,args.allow_checkpoint_migration)
  assert 246<=checkpoint['next_tick']<args.ticks
  assert not args.trace_actors and not args.stop_actor_difference, 'Use --trace-actors-from for resumed replays'
 assert len(ram)==2048*len(rows), 'Incomplete reference RAM capture'
 pack=(OUT/'LVL000.DAT').read_bytes();initial_actors=0
 for slot in range(2,128):
  x,y,kind,direction,hp,flags,due=struct.unpack_from('<6BH',pack,96064+slot*8)
  if kind:
   assert (x*8,y*8,kind,hp,due)==(ram[0x480+slot]*2,ram[0x500+slot]*2,ram[0x400+slot],ram[0x580+slot]&127,ram[0x600+slot]), ('initial actor mismatch',slot)
   initial_actors+=1
 d=out/'native';d.mkdir(parents=True,exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for f in OUT.glob(pattern):
   target=d/f.name
   if f.suffix=='.DAT':
    # Immutable SD assets can be shared with this archived firmware. Keep
    # configuration and ROM files private; avoid another 39 MB per replay.
    if target.exists():target.unlink()
    try:target.hardlink_to(f.resolve())
    except OSError:shutil.copy2(f,target)
   else:shutil.copy2(f,target)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  kind_checks=0
  def check_actor_kinds(native,tick):
   nonlocal kind_checks
   if not args.check_actor_kinds:return
   kinds=api.memory('SPIRAM',15808,128)
   nes_kinds=api.memory('SPIRAM',97088+0x400,128) if 'active_bits' not in sym else None
   for slot in range(2,128):
    kind=native[slot*8+2]
    if not kind:continue # Static objects do not use native actor records.
    assert kinds[slot]==kind,('collision kind mismatch',tick,slot,kind,kinds[slot])
    if nes_kinds is not None:assert nes_kinds[slot]==kind,('scheduler kind mismatch',tick,slot)
    kind_checks+=1
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n],z),'little')
  def read_many(fields):
   """Read one paused state in a single ordered debugger batch."""
   commands=[f'READ_MEM SRAM {sym[n]&4095} {z}' for n,z in fields]
   assert all((sym[n]&4095)+z<=4096 for n,z in fields)
   replies=[]
   for offset in range(0,len(commands),8):replies.extend(api.commands(commands[offset:offset+8]))
   return {n:int.from_bytes(bytes(reply['values']),'little') for (n,z),reply in zip(fields,replies)}
  def write(n,v,z=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(z,'little'))))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  applied_nmis=0;modal_elapsed=0;rank_intervals={};rank_screens=[]
  def drain_early_nmi(deferred=0):
   cache=(sym['s240_cache']&4095)+512+8
   head,tail=api.memory('SRAM',cache+0x6e-0x60,2)
   tail=replay_queue_inputs(head,tail,read('health_clock'),dict(before=1,during=0),deferred=deferred)
   api.command(f'WRITE_MEM SRAM {cache+0x6f-0x60} {tail}')
   write('health_clock',max(0,read('health_clock')-1))
   write('game_frame',(read('game_frame',2)+1)&65535,2)
  def advance_to_health(tick):
   nonlocal applied_nmis,modal_elapsed
   applied_nmis=0;modal_elapsed=0;actions=0
   if tick+1==args.debug_update and tick not in scan_nmis:
    run('gauntlet_actor_scan_begin')
    (out/'debug-scan.sram').write_bytes(api.memory('SRAM',0,4096))
    (out/'debug-scan.spi').write_bytes(api.memory('SPIRAM',0,131072))
    (out/'debug-scan-regs.json').write_text(json.dumps(api.command('READ_REGS')))
   if tick in scan_nmis:
    run('gauntlet_actor_scan_begin')
    if tick+1==args.debug_update:
     (out/'debug-scan.sram').write_bytes(api.memory('SRAM',0,4096))
     (out/'debug-scan.spi').write_bytes(api.memory('SPIRAM',0,131072))
     (out/'debug-scan-regs.json').write_text(json.dumps(api.command('READ_REGS')))
    for event in scan_nmis[tick]:
     while actions<event['actions']:
      api.command(f'BREAK SET {sym["HealthTick"]//2}')
      run('NativeActor');regs=api.command('READ_REGS')
      api.command(f'BREAK CLEAR {sym["HealthTick"]//2}')
      assert (regs['pc']&32767)==sym['NativeActor']//2, ('actor scan ended before captured NMI',tick,actions,regs['pc'],sym['NativeActor']//2,sym['HealthTick']//2,event)
      if tick+1==args.debug_update:print('DEBUG_DISPATCH',actions,regs['regs'][22],read('monster_tick',2),flush=True)
      # Unsupported native records return without processing an actor. The
      # NES capture excludes them too; their dispatch frequency can differ
      # because those special actor cooldowns are not implemented yet.
      slot=regs['regs'][22]
      kind=api.memory('SPIRAM',15808+slot,1)[0]
      supported=supported_actor_kind(kind)
      queue_head=api.memory('SRAM',(sym['s240_cache']&4095)+512+8+0x6e-0x60,1)[0]
      ret=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
      api.command('STEP_INTO');api.command(f'RUN_TO {ret}');api.wait();actions+=supported
     # Stage-zero interrupts happen during player/world drawing, before this
     # scan breakpoint. Preserve commands produced after the actual interrupt,
     # just as we preserve the unfinished part of an actor action below.
     deferred=event['pre_scan_deferred'] if event['stage']==0 else 0
     if event['in_action']:
      head=api.memory('SRAM',(sym['s240_cache']&4095)+512+8+0x6e-0x60,1)[0]
      enqueued=(head-queue_head)&15
      assert event['enqueued']<=enqueued,('enqueue timing',tick,event,enqueued)
      deferred=enqueued-event['enqueued']
     drain_early_nmi(deferred);applied_nmis+=1
   if tick in rank_intervals:
    replay_rank(tick)
    modal_elapsed=clock_timing[tick]['frames']-sum(clock_timing[tick][k] for k in ('before','during','after'))
   else:run('HealthTick')
  def clock_inputs(tick,elapsed):
   timing=clock_timing[tick]
   assert timing['frames']==elapsed
   timing=dict(timing)
   timing['before']-=applied_nmis;timing['frames']-=applied_nmis+modal_elapsed
   assert timing['before']>=0

   # The same captured NMIs also consume native drawing-queue entries.
   # Previously only HealthTick's post-check NMIs drained this queue, so
   # a pre-check NMI (especially on health reset) left actors stalled.
   cache=(sym['s240_cache']&4095)+512+8
   # CPU is paused: batch independent reads and then ordered writes to avoid
   # a debugger round trip for each byte. These remain captured timing inputs.
   assert (sym['game_frame']&4095)+2<=4096
   replies=api.commands([f'READ_MEM SRAM {cache+0x6e-0x60} 2',
                         f'READ_MEM SRAM {sym["health_clock"]&4095} 1',
                         f'READ_MEM SRAM {sym["game_frame"]&4095} 2'])
   head,tail=replies[0]['values'];health_clock=replies[1]['values'][0]
   game_frame=int.from_bytes(bytes(replies[2]['values']),'little')
   tail=replay_queue_inputs(head,tail,health_clock,timing)
   clock,phase,after=replay_clock_inputs(health_clock,game_frame&255,timing)
   game_frame=(game_frame+timing['before']+timing['during'])&65535
   api.commands([f'WRITE_MEM SRAM {cache+0x6f-0x60} {tail}',
                 f'WRITE_MEM SRAM {sym["health_clock"]&4095} {clock}',
                 f'WRITE_MEM SRAM {sym["game_frame"]&4095} {game_frame&255} {game_frame>>8}',
                 f'WRITE_REG R24 {after}'])
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('MonstersTick')
  checkpoint_schema=tas_checkpoint.fields(api,OUT) if args.checkpoint_dir or checkpoint else None
  checkpoint_assets=tas_checkpoint.assets(OUT) if args.checkpoint_dir else None
  first=rows[0]
  assert (read('gauntlet_level'),read('player_class'),read('player_px',2),read('player_py',2))==(first['level'],first['hero'],first['x'],first['y'])
  write('player_health',first['health'],2);write('player_bombs',0)
  write('player_keys',ram[0xae]);write('player_bombs',ram[0xb0])
  api.command(f'WRITE_MEM SPIRAM {97088+8} {ram[8]}') # retained initial menu countdown; never patched at room entry
  write('password_key',ram[0xd8]+256*ram[0xd9],2) # initial menu timing seed, never patched at room entry
  write('health_clock',ram[9]);write('game_frame',ram[5]+256*ram[6],2) # captured timing inputs
  if args.work_limit is not None:write('monster_work_limit',args.work_limit)
  comparisons=[];actor_divergence=None;stopped_reason=None;actor_trace=[];ghost_contact=None;second_ghost_contact=None;ghost_179=None
  for i,r in enumerate(rows[:args.ticks] if checkpoint is None else []):
   if r['level']!=first['level'] or rows[i+1]['level']!=first['level']:break
   if read('monster_paused'):
    stopped_reason=dict(tick=i,reason='Native control flow entered a pause',transition=read('player_transition'),paused=read('monster_paused'));break
   # NES latched pad $9d: A B Select Start Up Down Left Right.
   mask=sum(native for nes,native in ((128,256),(64,1),(32,4),(16,8),(8,16),(4,32),(2,64),(1,128)) if r['input']&nes)
   if i:api.command('STEP_INTO');run('MonstersTick')
   api.commands([f'WRITE_REG R24 {mask&255}',f'WRITE_REG R25 {mask>>8}'])
   begin=api.command('READ_REGS')['cycle']
   try:advance_to_health(i)
   except Exception:
    print('Clock breakpoint failed at update',i,'paused',read('monster_paused'),'transition',read('player_transition'),'enabled',read('player_enabled'),flush=True);raise
   elapsed=rows[i+1]['frame']-r['frame'];assert 1<=elapsed<=255
   clock_inputs(i,elapsed)
   run('gauntlet_frame_ready')
   cycles=api.command('READ_REGS')['cycle']-begin
   expected=rows[i+1]
   actual={k:read(n,z) for k,n,z in [('x','player_px',2),('y','player_py',2),('health','player_health',2),('keys','player_keys',1),('bombs','player_bombs',1)]}
   rr=ram[(i+1)*2048:(i+2)*2048]
   target={k:expected[k] for k in ('x','y','health')};target.update(keys=rr[0xae],bombs=rr[0xb0])
   assert read('game_frame',2)==rr[5]+256*rr[6],('frame phase',i,read('game_frame',2),rr[5]+256*rr[6])
   clock=read('health_clock');assert clock==rr[9],('health clock',i,clock,rr[9])
   comparisons.append(dict(transition=read('player_transition'),pose=read('player_pose'),nes_pose=rr[0x580],nes_transition=rr[0x600] if rr[15]==17 else 0,tick=i,frame=r['frame'],input=r['input'],expected=target,actual=actual,cycles=cycles,missed=read('s240_missed'),differences=[k for k in target if actual[k]!=target[k]]))
   if i==110:
    ghost=struct.unpack('<6BH',api.memory('SPIRAM',96064+4*8,8))
    ghost_contact=dict(update=111,slot=4,expected_kind=rr[0x404],actual_kind=ghost[2],x=ghost[0]*8,y=ghost[1]*8,health=actual['health'])
   if i==111:
    ghost=struct.unpack('<6BH',api.memory('SPIRAM',96064+14*8,8))
    second_ghost_contact=dict(update=112,slot=14,expected_kind=rr[0x40e],actual_kind=ghost[2],x=ghost[0]*8,y=ghost[1]*8,health=actual['health'])
   if i==178:
    ghost=struct.unpack('<6BH',api.memory('SPIRAM',96064+9*8,8))
    ghost_179=dict(update=179,slot=9,expected_kind=rr[0x409],expected_position=[rr[0x489]*2,rr[0x509]*2],actual_kind=ghost[2],x=ghost[0]*8,y=ghost[1]*8,health=actual['health'])
   if args.trace_actors or (args.trace_actors_from is not None and i+1>=args.trace_actors_from):
    native=api.memory('SPIRAM',96064,1024)
    check_actor_kinds(native,i)
    actor_trace.append(dict(tick=i,shots=list(api.memory('SRAM',sym['shots'],12)),wall_kind=api.memory('SPIRAM',json.loads((OUT/'level1.json').read_text())['regions']['LEVEL_OBJECT_KIND']+10,1)[0],cursor=read('monster_cursor'),work=read('monster_work'),actors=[list(struct.unpack_from('<6BH',native,slot*8)) for slot in range(128)]))
   if actor_divergence is None and {'x','y'}&set(comparisons[-1]['differences']):
    native=api.memory('SPIRAM',96064,1024);near=[]
    for slot in range(2,128):
     x,y,kind,direction,hp,flags,due=struct.unpack_from('<6BH',native,slot*8)
     ex,ey,ek=rr[0x480+slot]*2,rr[0x500+slot]*2,rr[0x400+slot]
     if (kind and abs(x*8-actual['x'])<48 and abs(y*8-actual['y'])<48) or (ek and abs(ex-target['x'])<48 and abs(ey-target['y'])<48):
      near.append(dict(slot=slot,expected=dict(x=ex,y=ey,kind=ek,state=rr[0x580+slot],cooldown=rr[0x600+slot]),actual=dict(x=x*8,y=y*8,kind=kind,hp=hp,due=due)))
    actor_divergence=dict(tick=i,nearby_actors=near,nes_health_clock=rr[9],native_tick=read('monster_tick',2))
    actor_divergence['player_attack']=read('player_attack')
    actor_divergence['interaction_work']=read('interaction_work')
    actor_divergence['objects']=list(api.memory('SPIRAM',json.loads((OUT/'level1.json').read_text())['regions']['LEVEL_OBJECT_KIND'],128))
  arrival=None;phase_at_route=None;route_inputs=[];route_transitions=[]
  movie=[s for s in (ROOT/'build/tas/reference.fm2').read_text().splitlines() if s.startswith('|')]
  # As with gameplay rows, inject the input accepted by the original
  # controller reader, not raw movie buttons before its stability filter.
  results_polls={}
  assert (ROOT/'build/tas/results-inputs/done.txt').exists(), 'Capture results controller inputs first'
  for line in (ROOT/'build/tas/results-inputs/controller.jsonl').read_text().splitlines():
   event=json.loads(line);results_polls.setdefault(event['tick'],[]).append(event)
  # Independent counter-writer trace identifies sampled route NMIs. Values
  # are checked against the reference, never copied into native game state.
  phase_events=[json.loads(s) for s in (ROOT/'build/tas/transition-phase/events.jsonl').read_text().splitlines()]
  phase_updates=[(i,e) for i,e in enumerate(phase_events) if e['event']=='update']
  assert len(phase_updates)==len(rows)
  for tick in range(len(rows)-1):
   if rows[tick]['level']!=rows[tick+1]['level']:continue
   first_event,_=phase_updates[tick];last_event,_=phase_updates[tick+1]
   writes=[e for e in phase_events[first_event+1:last_event] if e['event']=='write']
   if any(e['pc']==0x88c6 for e in writes):rank_intervals[tick]=writes
  def replay_rank(tick):
   writes=rank_intervals[tick]
   assert all(e['pc'] in (0x88c6,0x9a66,0x80f2) for e in writes),('Unsupported rank-screen writer',tick)
   resets=[e for e in writes if e['pc']==0x88c6]
   countdown=[e for e in writes if e['pc']==0x9a66]
   assert len(resets)==1 and resets[0]['value']==8 and len(countdown)>=32
   def sample(frame,latched=None):
    pad=movie[frame-1].split('|')[2]
    mask=sum(native for char,native in zip(pad,(128,64,32,16,8,4,1,256)) if char!='.')
    if latched is not None:
     mask=sum(native for nes,native in ((128,256),(64,1),(32,4),(16,8),(8,16),(4,32),(2,64),(1,128)) if latched&nes)
    run('ReadJoypad');write('joypad1_status_lo',mask,2);write('joypad2_status_lo',0,2);api.command('STEP_INTO')
    return mask
   run('RankScreen');health=read('player_health',2)
   guard_start=sym['__bss_end']&65535;guard_end=api.command('READ_REGS')['sp']-32
   assert guard_end>guard_start,'No rank-screen stack headroom'
   for address in range(guard_start,guard_end,64):
    api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(['165']*min(64,guard_end-address)))
   run('RouteTick');assert read('game_frame',2)==1800
   # $c353 requires two identical physical samples. The first modal poll
   # retains the gameplay latch; the next poll accepts the changed input.
   sample(countdown[0]['frame']-1,rows[tick]['input']);run('RouteTick')
   inputs=[]
   for event in countdown:
    mask=sample(event['frame']);run('RouteTick')
    phase=read('game_frame')
    assert phase==event['value'],('rank countdown',tick,event,phase)
    inputs.append(dict(frame=event['frame'],buttons=mask,phase=phase))
   frame=countdown[-1]['frame']+1
   while True:
    mask=sample(frame)
    if not mask&8:break
    run('RouteTick');frame+=1
   run('HealthTick')
   assert read('player_health',2)==health,'Rank screen must not heal the player'
   assert read('game_frame',2)==1800-len(countdown)
   guard=api.memory('SRAM',guard_start&4095,guard_end-guard_start)
   untouched=next((i for i,b in enumerate(guard) if b!=165),len(guard))
   assert untouched>=32,('rank-screen stack guard',untouched)
   rank_screens.append(dict(update=tick+1,inputs=inputs,release_frame=frame,remaining=read('game_frame',2),health_unchanged=True,stack_guard_untouched=untouched))
   (out/'rank-screens.json').write_text(json.dumps(rank_screens,indent=2)+'\n')
  def replay_route(departure):
   source,target=rows[departure:departure+2]
   first_event,before=phase_updates[departure];last_event,after=phase_updates[departure+1]
   assert (before['frame'],before['level'],before['phase'])==(source['frame'],source['level'],ram[departure*2048+5])
   assert (after['frame'],after['level'],after['phase'])==(target['frame'],target['level'],ram[(departure+1)*2048+5])
   writes=[e for e in phase_events[first_event+1:last_event] if e['event']=='write']
   assert all(e['pc'] in (0x9aa8,0x80f2,0x88c6,0x9a66,0x9acf) for e in writes), 'Unsupported transition clock writer'
   def movie_mask(frame):
    pad=movie[frame-1].split('|')[2]
    return sum(native for char,native in zip(pad,(128,64,32,16,8,4,1,256)) if char!='.')
   def screen_input(mask):
    run('ReadJoypad')
    write('joypad1_status_lo',mask,2);write('joypad2_status_lo',0,2)
    api.command('STEP_INTO')
   countdown=[e for e in writes if e['pc']==0x9a66]
   resets=[e for e in writes if e['pc']==0x88c6]
   assert bool(countdown)==bool(resets)
   results=None
   frames=[e['frame'] for e in writes if e['pc']==0x9aa8]
   assert frames and len(frames)==len(set(frames))
   api.command('SET_INPUT 0 0 1');api.command('STEP_INTO')
   hint_events=[e for e in writes if e['pc']==0x9acf]
   hint=None
   if hint_events:
    assert not countdown
    run('gauntlet_hint_ready')
    hint=dict(inputs=[])
    for event in hint_events:
     mask=movie_mask(event['frame']);screen_input(mask);run('RouteTick')
     # HealthTick already credits the gameplay boundary NMI that the NES
     # takes after loading. It remains one ahead during modal screens.
     phase=read('game_frame')
     assert phase==(event['value']+1)&255,('hint phase',event,phase)
     hint['inputs'].append(dict(frame=event['frame'],buttons=mask,phase=phase))
    frame=hint_events[-1]['frame']+1
    while True:
     mask=movie_mask(frame);screen_input(mask)
     if not mask&8:break
     run('RouteTick');frame+=1
    hint['release_frame']=frame
   if countdown:
    assert len(resets)==1 and resets[0]['value']==8
    run('RouteTick')
    assert read('room_frames',2)==1800 and read('game_frame')==8
    polls=results_polls.get(departure,[])
    entry=[e for e in polls if e['pc']==0x86be]
    assert len(entry)==1 and entry[0]['phase']==1800,('Extend results entry-poll handling',departure,entry)
    def accepted_mask(event):
     pad=event['pad1']|event['pad2']
     return sum(native for nes,native in ((128,256),(64,1),(32,4),(16,8),(8,16),(4,32),(2,64),(1,128)) if pad&nes)
    screen_input(accepted_mask(entry[0]));run('RouteTick')
    main_polls={e['frame']:e for e in polls if e['pc']==0x873e}
    assert len(main_polls)==sum(e['pc']==0x873e for e in polls)
    results=dict(initial_countdown=1800,entry_poll=entry[0],controller_polls=polls,inputs=[])
    for event in countdown:
     poll=main_polls.get(event['frame'])
     # No input is consumed after automatic completion or during the
     # fixed 32-frame tail. Zero is sufficient at those ignored polls.
     mask=accepted_mask(poll) if poll else 0
     screen_input(mask);run('RouteTick')
     actual_phase=read('game_frame')
     results['inputs'].append(dict(frame=event['frame'],buttons=mask,phase=actual_phase,expected_phase=event['value']))
     assert actual_phase==event['value'],('results countdown',results)
    results['remaining']=read('room_frames',2)
    assert results['remaining']==1800-len(countdown)
    # This is the unclocked release wait after the fade. Replay movie
    # release inputs without copying the reference timer into game state.
    release=[e for e in polls if e['pc']==0x8757]
    assert release and not accepted_mask(release[-1])&8
    for index,poll in enumerate(release):
     mask=accepted_mask(poll);screen_input(mask)
     if index+1<len(release):
      assert mask&8;run('RouteTick')
    results['release_frame']=release[-1]['frame']
   run('gauntlet_route_ready')
   assert read('gauntlet_level_request')==target['level']
   entry_phase=read('game_frame');inputs=[]
   for index,frame in enumerate(frames):
    pad=movie[frame-1].split('|')[2]
    mask=sum(native for char,native in zip(pad,(128,64,32,16,8,4,1,256)) if char!='.')
    inputs.append(dict(frame=frame,buttons=mask))
    run('ReadJoypad')
    write('joypad1_status_lo',mask,2);write('joypad2_status_lo',0,2)
    api.command('STEP_INTO')
    if index+1<len(frames):run('RouteTick')
   assert any(p['buttons']&(256|1|4|8) for p in inputs) and not inputs[-1]['buttons']&(256|1|4|8)
   run('gauntlet_level_loaded');run('MonstersTick')
   rr=ram[(departure+1)*2048:(departure+2)*2048]
   actual=dict(level=read('gauntlet_level'),x=read('player_px',2),y=read('player_py',2),health=read('player_health',2),keys=read('player_keys'),bombs=read('player_bombs'),health_clock=read('health_clock'))
   expected=dict(level=target['level'],x=target['x'],y=target['y'],health=target['health'],keys=rr[0xae],bombs=rr[0xb0],health_clock=rr[9])
   phase=read('game_frame')
   if results is not None:
    results['password_symbols']=list(api.memory('SPIRAM',120196,16))
    results['expected_password_symbols']=list(rr[0xc8:0xd8])
    assert results['password_symbols']==results['expected_password_symbols'],('results password',departure+1,results)
   record=dict(update=departure+1,source=source['level'],destination=target['level'],results=results,hint=hint,route_entry_phase=entry_phase,inputs=inputs,arrival=actual,expected=expected,phase=phase,expected_phase=rr[5],room_entry_override=False)
   record['differences']=[k for k in expected if actual[k]!=expected[k]]
   if phase!=rr[5]:record['differences'].append('phase')
   kinds=api.memory('SPIRAM',97088+0x400,128)
   record['exit_slots']=[s for s in range(2,128) if kinds[s]==16]
   record['expected_exit_slots']=[s for s in range(2,128) if rr[0x400+s]==16]
   if record['exit_slots']!=record['expected_exit_slots']:record['differences'].append('exit_selection')
   route_transitions.append(record)
   (out/'routes-replay.json').write_text(json.dumps(route_transitions,indent=2)+'\n')
   if args.checkpoint_dir and not record['differences']:
    tas_checkpoint.save(api,OUT,ROOT/args.checkpoint_dir,departure+1,target['level'],reference_hash,checkpoint_schema,checkpoint_assets,args.resume_checkpoint)
   return actual if not record['differences'] else None,entry_phase,inputs
  if len(comparisons)==245 and all(not c['differences'] for c in comparisons):
   arrival,phase_at_route,route_inputs=replay_route(245)
  if checkpoint:
   # Load the selected room with the current executable to rebuild renderer,
   # audio, pointers and caller stack. Restore simulation data only afterward.
   hero=next(f for f in checkpoint['fields'] if f['name']=='player_class')
   write('player_class',int.from_bytes(bytes.fromhex(hero['value']),'little'))
   write('player_transition',0);write('gauntlet_level_request',checkpoint['level'])
   api.command('STEP_INTO');run('gauntlet_level_loaded');run('MonstersTick')
   assert read('gauntlet_level')==checkpoint['level']
   tas_checkpoint.restore(api,checkpoint,checkpoint_spi,checkpoint_schema)
   arrival={'checkpoint':checkpoint['next_tick']}
  continuation=[];next_actor_difference=None
  if arrival is not None:
   ready_tick=checkpoint['next_tick'] if checkpoint else 246
   for i in range(ready_tick,min(args.ticks,len(rows)-1)):
    r,expected=rows[i:i+2]
    if expected['level']!=r['level']:
     first_event,_=phase_updates[i];last_event,_=phase_updates[i+1]
     writers={e['pc'] for e in phase_events[first_event+1:last_event] if e['event']=='write'}
     if not writers<={0x9aa8,0x80f2,0x88c6,0x9a66,0x9acf}:
      stopped_reason=dict(update=i+1,reason='Results/other screen timing is not yet supported by replay',source=r['level'],destination=expected['level'],counter_writers=sorted(writers))
      break
     route_arrival,_,_=replay_route(i)
     if route_arrival is None:
      stopped_reason=dict(update=i+1,reason='Route arrival differs from reference',transition=route_transitions[-1])
      break
     ready_tick=i+1;continue
    if i!=ready_tick:api.command('STEP_INTO');run('MonstersTick')
    assert read('gauntlet_level')==r['level']
    before_work=None
    if args.trace_actors or (args.trace_actors_from is not None and i+1>=args.trace_actors_from):
     before_work={n:read(n) for n in ('player_dirty','player_invulnerable','player_notice','door_group','exit_next')}
     before_work['nes_scan']=list(api.memory('SPIRAM',97088,144))
     before_work.update(shots=list(api.memory('SRAM',sym['shots'],12)),fireballs=list(api.memory('SPIRAM',120160,36)),camera=[read('s240_x',2),read('s240_y',2)])
    mask=sum(native for nes,native in ((128,256),(64,1),(32,4),(16,8),(8,16),(4,32),(2,64),(1,128)) if r['input']&nes)
    api.commands([f'WRITE_REG R24 {mask&255}',f'WRITE_REG R25 {mask>>8}'])
    if i+1==args.debug_update:
     (out/'debug-before.sram').write_bytes(api.memory('SRAM',0,4096))
     (out/'debug-before.spi').write_bytes(api.memory('SPIRAM',0,131072))
     (out/'debug-before-regs.json').write_text(json.dumps(api.command('READ_REGS')))
    begin=api.command('READ_REGS')['cycle']
    advance_to_health(i);elapsed=expected['frame']-r['frame'];assert 1<=elapsed<=255
    clock_inputs(i,elapsed)
    stages=None
    if args.profile_stages:
     run('gauntlet_monsters_end');world_end=api.command('READ_REGS')['cycle']
     run('PlayerSpritesDraw');draw_start=api.command('READ_REGS')['cycle']
     stages=dict(world=world_end-begin,prepare=draw_start-world_end)
    run('gauntlet_frame_ready')
    if stages is not None:stages['draw']=api.command('READ_REGS')['cycle']-draw_start
    observed=read_many([('player_px',2),('player_py',2),('player_health',2),('player_keys',1),('player_bombs',1),('health_clock',1),('game_frame',2),('s240_missed',1)]+[(n,1) for n in ('player_upgrades','player_repellent','player_repellent_time') if n in sym])
    actual={k:observed[n] for k,n in [('x','player_px'),('y','player_py'),('health','player_health'),('keys','player_keys'),('bombs','player_bombs'),('clock','health_clock')]}
    rr=ram[(i+1)*2048:(i+2)*2048]
    phase_actual=observed['game_frame'];phase_expected=rr[5]+256*rr[6]
    target={k:expected[k] for k in ('x','y','health')};target.update(keys=rr[0xae],bombs=rr[0xb0],clock=rr[9])
    # Equipment is persistent gameplay state, even before its effect changes
    # movement or damage. Older firmware has no upgrade storage (all zero).
    target['upgrades']=rr[0xac]
    actual['upgrades']=observed.get('player_upgrades',0)
    if 'player_repellent' in sym:
     target.update(repellent=int(bool(rr[0xaa]&2)),repellent_time=rr[0x15])
     actual.update(repellent=observed['player_repellent'],repellent_time=observed['player_repellent_time'])
    result=dict(tick=i,update=i+1,frame=r['frame'],level=r['level'],input=r['input'],expected=target,actual=actual,cycles=api.command('READ_REGS')['cycle']-begin,missed=observed['s240_missed'],differences=[k for k in target if actual[k]!=target[k]])
    if phase_actual!=phase_expected:
     result['expected']['phase']=phase_expected;result['actual']['phase']=phase_actual;result['differences'].append('phase')
    if stages is not None:result['stages']=stages
    continuation.append(result)
    if (i+1)%1000==0:
     print(json.dumps(dict(progress_update=i+1,level=r['level'],differences=result['differences'])),flush=True)
    if args.profile_stages and (i+1)%100==0:
     print(json.dumps(dict(update=i+1,stages=stages,missed=result['missed'])),flush=True)
    if args.trace_actors or (args.trace_actors_from is not None and i+1>=args.trace_actors_from):
     native=api.memory('SPIRAM',96064,1024)
     check_actor_kinds(native,i)
     actor_trace.append(dict(tick=i,before_work=before_work,cursor=read('monster_cursor'),work=read('monster_work'),actors=[list(struct.unpack_from('<6BH',native,slot*8)) for slot in range(128)]))
    if args.stop_actor_difference and i>=589:
     from check_tas_actor_states import compare as compare_actor_states
     next_actor_difference=compare_actor_states(actor_trace[-1:],ram,590)['first_difference']
    if result['differences'] or next_actor_difference:
     result['native_tick']=read('monster_tick',2)
     result['cursor']=read('monster_cursor')
     result['work']=read('monster_work')
     result['interaction_work']=read('interaction_work')
     (out/'continuation.sram').write_bytes(api.memory('SRAM',0,4096))
     (out/'continuation.spi').write_bytes(api.memory('SPIRAM',0,131072))
     break
  if checkpoint:
   # Prefix assertions must not be presented as rerun checks on a resumed run.
   report=dict(binary_sha256=tas_checkpoint.digest(d/'GAUNT128.UZE'),tas_compat=True,
               provisional=True,resumed_from=str(args.resume_checkpoint),
               checkpoint_source_sha256=checkpoint['firmware_sha256'],
               first_tick=checkpoint['next_tick'],continuation=continuation,
               route_transitions=route_transitions,stopped_reason=stopped_reason,
               next_difference=next((c for c in continuation if c['differences']),None),
               prefix_reverified=False,frame_timing_certified=False)
   (out/'comparison.json').write_text(json.dumps(report,indent=2))
   if args.trace_actors_from is not None:(out/'actor-trace.json').write_text(json.dumps(actor_trace))
   print(json.dumps({k:v for k,v in report.items() if k not in ('continuation','route_transitions')},indent=2))
   return
  report=dict(binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),tas_compat=True,updates=len(comparisons),first_difference=next((c for c in comparisons if c['differences']),None),first_position_difference=next((c for c in comparisons if {'x','y'}&set(c['differences'])),None),comparisons=comparisons,scope='Gameplay, treasure results and captured route transitions; logical updates; initial inventory/clock phase normalized; health clock uses NES frame intervals; native screen inputs advance generator phase without room-entry edits; other scheduling not normalized')
  report['next_actor_difference']=next_actor_difference
  report['actor_kind_checks']=kind_checks
  report['scan_nmi_timing_replayed']=True
  report['scan_nmi_deferred_enqueues_preserved']=True
  report['pre_scan_nmi_deferred_enqueues_preserved']=True
  report['scan_return_boundary_timing_replayed']=True
  report['scan_nmi_capture_through_tick']=scan_coverage
  report['frame_overruns_allowed']=args.allow_frame_overruns
  report['route_transitions']=route_transitions
  report['rank_screens']=rank_screens
  report['treasure_results_update_2872_regression_passed']=any(
   t['update']==2872 and t['results'] is not None
   and t['results']['remaining']==1767 and len(t['results']['inputs'])==33
   and t['arrival']==t['expected'] and t['phase']==t['expected_phase']
   and not t['room_entry_override'] for t in route_transitions)
  report['treasure_results_update_2872_timing_passed']=any(
   t['update']==2872 and t['results'] is not None
   and t['results']['remaining']==1767 and len(t['results']['inputs'])==33
   and all(p['phase']==p['expected_phase'] for p in t['results']['inputs'])
   and t['phase']==t['expected_phase'] and not t['room_entry_override']
   for t in route_transitions)
  report['level4_to8_transition_regression_passed']=any(
   t['source']==4 and t['destination']==8 and t['arrival']==t['expected']
   and t['phase']==t['expected_phase'] and not t['room_entry_override'] for t in route_transitions)
  report['level8_to9_transition_regression_passed']=any(
   t['source']==8 and t['destination']==9 and t['arrival']==t['expected']
   and t['phase']==t['expected_phase'] and not t['room_entry_override'] for t in route_transitions)
  report['level9_to10_transition_regression_passed']=any(
   t['source']==9 and t['destination']==10 and t['arrival']==t['expected']
   and t['phase']==t['expected_phase'] and not t['room_entry_override'] for t in route_transitions)
  report['continuation']=continuation
  death_hit=next((c for c in continuation if c['update']==2120),None)
  if death_hit is not None:
   report['death_contact_update_2120_regression_passed']=not death_hit['differences']
   if args.trace_actors:
    report['death_contact_update_2120_regression_passed'] &= next(t for t in actor_trace if t['tick']==2119)['actors'][10][4]==19
   assert report['death_contact_update_2120_regression_passed'], 'Death must drain health and consume one charge'
  if args.trace_actors and any(t['tick']==1849 for t in actor_trace):
   from check_tas_actor_states import compare as compare_actor_states
   wall_trace=[t for t in actor_trace if 1837<=t['tick']<=1849]
   report['switch_wall_update_1838_regression_passed']=compare_actor_states(wall_trace,ram,1838)['passed']
   assert report['switch_wall_update_1838_regression_passed'], 'Triggered walls must consume redraw queue capacity before generators run'
  if args.trace_actors and any(t['tick']==1850 for t in actor_trace):
   from check_tas_actor_states import compare as compare_actor_states
   trigger_trace=[t for t in actor_trace if t['tick']==1850]
   report['trigger_unlink_update_1851_regression_passed']=compare_actor_states(trigger_trace,ram,1851)['passed']
   assert report['trigger_unlink_update_1851_regression_passed'], 'Activated trigger must no longer block the demon diagonal'
  if args.trace_actors and any(t['tick']==1741 for t in actor_trace):
   corner=next(t for t in actor_trace if t['tick']==1740)['actors'][43]
   following=next(t for t in actor_trace if t['tick']==1741)['actors'][43]
   report['demon_grid_collision_update_1741_regression_passed']=corner[2]==34 and corner[4]==1 and following[2]==0
   assert report['demon_grid_collision_update_1741_regression_passed'], 'Demon shot skips collision at grid intersection, then hits next update'
  if args.trace_actors and any(t['tick']==2344 for t in actor_trace):
   from check_tas_actor_states import compare as compare_actor_states
   doors=[t for t in actor_trace if 2343<=t['tick']<=2344]
   report['key_doors_update_2344_regression_passed']=compare_actor_states(doors,ram,2344)['passed'] and all(not c['differences'] for c in continuation if 2344<=c['update']<=2345)
   assert report['key_doors_update_2344_regression_passed'], 'Key doors must expand before actors in the contact update'
  if args.trace_actors and any(t['tick']==2561 for t in actor_trace):
   report['wall_wrap_update_2538_regression_passed']=check_wall_wrap_regression(actor_trace,ram)
   assert report['wall_wrap_update_2538_regression_passed'], 'Wrapped wall redraws must preserve the NES queue and actor scan'
  exit2842=next((c for c in continuation if c['update']==2842),None)
  if exit2842 is not None:
   report['exit_selection_update_2842_regression_passed']=not exit2842['differences'] and exit2842['actual']['y']==432
   assert report['exit_selection_update_2842_regression_passed'], 'Phase-selected treasure-room exit must snap the player into the original exit'
  block_corner=next((c for c in continuation if c['update']==9351),None)
  if block_corner is not None:
   report['diagonal_terrain_update_9350_regression_passed']=all(
    not c['differences'] for c in continuation if 9349<=c['update']<=9351)
   if args.trace_actors:
    from check_tas_actor_states import compare as compare_actor_states
    window=[t for t in actor_trace if 9348<=t['tick']<=9350]
    report['diagonal_terrain_update_9350_regression_passed'] &= compare_actor_states(window,ram,9349)['passed']
   assert report['diagonal_terrain_update_9350_regression_passed'], 'Diagonal terrain must prevent pushing the adjacent block and leave no melee recovery'
  if args.trace_actors and any(c['update']==9449 for c in continuation):
   from check_prescan9448 import check as check_prescan9448
   report['pre_scan_update_9448_regression_passed']=check_prescan9448(actor_trace,ram,continuation)
   assert report['pre_scan_update_9448_regression_passed'], 'Pre-scan NMI must retain drawing commands queued after the interrupt'
  if args.trace_actors and any(c['update']==9665 for c in continuation):
   from check_ghost9646 import check_replay as check_exit_scan9646
   report['exit_scan_update_9646_regression_passed']=check_exit_scan9646(actor_trace,ram)
   assert report['exit_scan_update_9646_regression_passed'], 'Exit entry must preserve the suspended actor scan and ghost cooldown'
  if any(c['update']==9921 for c in continuation):
   from check_hit9921 import check_replay as check_melee_armour9921
   report['melee_armour_update_9921_regression_passed']=check_melee_armour9921(continuation)
   assert report['melee_armour_update_9921_regression_passed'], 'Grunt melee must use the NES armour-aware damage table'
  if any(c['update']==12631 for c in continuation):
   from check_key12631 import check_replay as check_chest12631
   report['chest_open_update_12631_regression_passed']=check_chest12631(continuation)
   assert report['chest_open_update_12631_regression_passed'], 'Blocked chest contact must spend a key and reveal its contents'
  if any(c['update']==12636 for c in continuation):
   from check_speed12636 import check_replay as check_speed12636
   report['speed_pickup_update_12636_regression_passed']=check_speed12636(continuation)
   assert report['speed_pickup_update_12636_regression_passed'], 'Speed equipment must affect movement on the pickup update'
  if any(c['update']==12785 for c in continuation):
   from check_scan12785 import check_replay as check_hidden_wall12785
   report['hidden_wall_update_12785_regression_passed']=check_hidden_wall12785(continuation)
   assert report['hidden_wall_update_12785_regression_passed'], 'Hidden wall contents and neighbor redraws must preserve the actor scan'
  if any(c['update']==13106 for c in continuation):
   from check_move12985 import check_replay as check_stun12985
   report['stun_update_12985_regression_passed']=check_stun12985(continuation)
   assert report['stun_update_12985_regression_passed'], 'Stun must precede movement and retain its final clearing dispatch'
  if any(c['update']==13177 for c in continuation):
   from check_foreground13177 import check_replay as check_speed_melee13177
   report['speed_melee_update_13177_regression_passed']=check_speed_melee13177(continuation)
   assert report['speed_melee_update_13177_regression_passed']
  repellent=next((c for c in continuation if c['update']==9296),None)
  if repellent is not None:
   pickup=next(c for c in continuation if c['update']==9251)
   report['repellent_update_9251_regression_passed']=(
    not pickup['differences'] and pickup['actual']['repellent']==1
    and pickup['actual']['repellent_time']==11 and not repellent['differences']
    and repellent['actual']['health']==400)
   if args.trace_actors:
    from check_tas_actor_states import compare as compare_actor_states
    window=[t for t in actor_trace if 9250<=t['tick']<9296]
    report['repellent_update_9251_regression_passed'] &= compare_actor_states(window,ram,9251)['passed']
   assert report['repellent_update_9251_regression_passed'], 'Repellent pickup must reverse pursuit with its original timer and prevent the extra hit at 9296'
  report['next_difference']=next((c for c in continuation if c['differences']),None)
  report['movement_update_320_regression_passed']=len(continuation)>=76 and all(not c['differences'] for c in continuation[:76])
  report['movement_update_323_regression_passed']=len(continuation)>=83 and all(not c['differences'] for c in continuation[:83])
  report['generator_update_330_regression_passed']=len(continuation)>=148 and all(not c['differences'] for c in continuation[:148])
  for update,name in ((464,'stun_edge_update_464'),(521,'partial_diagonal_update_521'),(553,'object_slide_update_553'),(605,'generated_ghost_update_605'),(891,'demon_hit_update_891'),(1014,'diagonal_melee_update_1014'),(1021,'fire_melee_update_1021'),(1037,'actor_seam_update_1037'),(1164,'generator_hit_update_1164'),(1248,'demon_absorption_update_1248'),(1471,'movement_probes_update_1471'),(1486,'exit_world_update_1486'),(3048,'aligned_contact_update_3048')):
   sample=next((c for c in continuation if c['update']==update),None)
   report[name+'_regression_passed']=sample is not None and not sample['differences']
  report['continuation_missed_video_frames']=max((c['missed'] for c in continuation),default=0)
  report['stopped_reason']=stopped_reason
  report['work_limit_override']=args.work_limit
  report['max_logic_to_frame_ready_cycles']=max(c['cycles'] for c in comparisons)
  report['missed_video_frames']=max(c['missed'] for c in comparisons)
  for update in (3365,4461):
   sample=next((c for c in continuation if c['update']==update),None)
   if sample:report[f'slime_movement_update_{update}_regression_passed']=not sample['differences']
  report['initial_actors_matched']=initial_actors
  report['first_position_actor_context']=actor_divergence
  report['level_pack_sha256']=hashlib.sha256(pack).hexdigest()
  report['initial_pickup_regression_passed']=len(comparisons)>=92 and all(not ({'x','y','keys','bombs'}&set(c['differences'])) for c in comparisons[:92])
  report['initial_movement_regression_passed']=len(comparisons)>=146 and all(not ({'x','y','keys','bombs'}&set(c['differences'])) for c in comparisons[:146])
  report['initial_health_regression_passed']=len(comparisons)>=110 and all(not c['differences'] for c in comparisons[:110])
  report['ghost_update_111']=ghost_contact
  report['ghost_update_111_regression_passed']=len(comparisons)>=111 and all(not c['differences'] for c in comparisons[:111]) and comparisons[110]['actual']['health']==791 and ghost_contact['actual_kind']==ghost_contact['expected_kind']==0
  report['ghost_update_112']=second_ghost_contact
  report['ghost_update_112_regression_passed']=len(comparisons)>=146 and all(not c['differences'] for c in comparisons[:146]) and comparisons[111]['actual']['health']==764 and second_ghost_contact['actual_kind']==second_ghost_contact['expected_kind']==0
  report['health_clock_frames_normalized']=True
  report['health_clock_nmi_order_replayed']=True
  report['health_clock_update_406_timing']=clock_timing[405]
  report['health_clock_update_406_regression_passed']=len(continuation)>=160 and all(not c['differences'] for c in continuation[:160])
  report['partial_clearance_update_409_regression_passed']=len(continuation)>=164 and all(not c['differences'] for c in continuation[:164])
  report['walking_melee_update_417_regression_passed']=len(continuation)>=171 and all(not c['differences'] for c in continuation[:171])
  report['terrain_corner_update_147_regression_passed']=len(comparisons)>=152 and all(not c['differences'] for c in comparisons[:152])
  report['queued_door_update_153_regression_passed']=len(comparisons)>=178 and all(not c['differences'] for c in comparisons[:178])
  report['ghost_update_179']=ghost_179
  # NES reuses slot 9 for a newly generated ghost in the same update.
  report['ghost_update_179_regression_passed']=len(comparisons)>=192 and all(not c['differences'] for c in comparisons[:192]) and (ghost_179['actual_kind']==0 if 'active_bits' in sym else ghost_179['actual_kind']==ghost_179['expected_kind'] and [ghost_179['x'],ghost_179['y']]==ghost_179['expected_position']) and ghost_179['expected_position']!=[408,32] and ghost_179['health']==708
  report['corner_update_193_regression_passed']=len(comparisons)>=211 and all(not c['differences'] for c in comparisons[:211])
  report['exit_update_212_regression_passed']=len(comparisons)>=245 and all(not c['differences'] for c in comparisons[:245]) and all(c['transition']==0 for c in comparisons[:215]) and all(c['transition']==c['nes_transition']+2 and (c['pose']&7)==c['nes_pose'] for c in comparisons[215:245])
  report['next_level_arrival']=arrival
  report['generator_frame_phase_normalization']=dict(initial=ram[5],room_entry_override=False,route_entry=phase_at_route,level5_reference=ram[246*2048+5],route_inputs=route_inputs,scope='Initial phase and gameplay intervals are timing inputs; native route press/release advances phase without any room-entry correction')
  report['brick_update_395_regression_passed']=len(continuation)>=149 and all(not c['differences'] for c in continuation[:149])
  report['movement_update_396_regression_passed']=len(continuation)>=151 and all(not c['differences'] for c in continuation[:151])
  report['melee_update_398_regression_passed']=len(continuation)>=152 and all(not c['differences'] for c in continuation[:152])
  # Preserve evidence even when a later regression assertion is unreachable.
  (out/'comparison.json').write_text(json.dumps(report,indent=2))
  if args.trace_actors or args.trace_actors_from is not None:(out/'actor-trace.json').write_text(json.dumps(actor_trace))
  if args.trace_actors:
   # Slot 10 is the hidden wall shot at update 211; it remains solid for 212's movement.
   report['secret_wall_deferred']=all(actor_trace[t]['wall_kind']==ram[(t+1)*2048+0x40a] for t in (210,211)) and actor_trace[210]['wall_kind']==4 and actor_trace[211]['wall_kind']==0
   assert report['secret_wall_deferred']
   if args.ticks>=398:
    contact=next(t for t in actor_trace if t['tick']==395)
    report['grunt_update_396_removed']=contact['actors'][62][2]==0
    assert report['grunt_update_396_removed'], 'Contact must kill grunt before the recovery tick'
   if args.ticks>=410:
    approach=next(t for t in actor_trace if t['tick']==408)
    contact=next(t for t in actor_trace if t['tick']==409)
    report['generator_update_409_retained']=approach['actors'][61][2]==0x1f and contact['actors'][61][2]==0
    assert report['generator_update_409_retained'], 'Generator must survive the partial move, then die on contact'
   if actor_trace[-1]['tick']>=678:
    melee={t['tick']:t for t in actor_trace if 658<=t['tick']<=678}
    report['blocked_melee_update_673_regression_passed']=all(melee[t]['actors'][31][2]==19 for t in range(658,676)) and melee[676]['actors'][31][2]==0
    assert report['blocked_melee_update_673_regression_passed'], 'Repeated melee must retain the second grunt until the next NES attack cycle'
  movement686=next((c for c in continuation if c['update']==686),None)
  if movement686 is not None:
   report['actor_clearance_update_686_regression_passed']=not movement686['differences']
   assert report['actor_clearance_update_686_regression_passed'], 'An existing side overlap must not block movement at update686'
  movement703=next((c for c in continuation if c['update']==703),None)
  if movement703 is not None:
   report['generator_melee_update_703_regression_passed']=not movement703['differences']
   if args.trace_actors:
    report['generator_melee_update_703_regression_passed'] &= next(t for t in actor_trace if t['tick']==700)['actors'][25][2]==0
   assert report['generator_melee_update_703_regression_passed'], 'Generator must die at701 and permit movement after melee recovery at703'
  hit709=next((c for c in continuation if c['update']==709),None)
  if hit709 is not None:
   report['ghost_update_709_regression_passed']=not hit709['differences']
   if args.trace_actors:
    report['ghost_update_709_regression_passed'] &= next(t for t in actor_trace if t['tick']==708)['actors'][85][2]==0
   assert report['ghost_update_709_regression_passed'], 'Far-edge ghost contact must deal damage and remove the ghost at709'
  if args.trace_actors and actor_trace[-1]['tick']>=1013:
   contact=next(t for t in actor_trace if t['tick']==1013)
   report['diagonal_melee_update_1014_regression_passed'] &= contact['actors'][48][2:5:2]==[28,1]
   assert report['diagonal_melee_update_1014_regression_passed'], 'Diagonal contact must attack before either axis moves'
  if args.trace_actors and actor_trace[-1]['tick']>=1020:
   finishing_hit=next(t for t in actor_trace if t['tick']==1018)
   report['fire_melee_update_1021_regression_passed'] &= finishing_hit['actors'][48][2]==0
   assert report['fire_melee_update_1021_regression_passed'], 'Firing must cancel melee so the next contact kills the generator before movement resumes'
  (out/'comparison.json').write_text(json.dumps(report,indent=2))
  if args.trace_actors or args.trace_actors_from is not None:(out/'actor-trace.json').write_text(json.dumps(actor_trace))
  print(json.dumps({k:v for k,v in report.items() if k not in ('comparisons','continuation')},indent=2))
  assert report['initial_pickup_regression_passed'], 'Initial TAS movement/pickup regression'
  if args.ticks>=395:assert report['brick_update_395_regression_passed'], 'TAS update395 deferred brick collision'
  if args.ticks>=397:assert report['movement_update_396_regression_passed'], 'TAS update396 grunt blocks player'
  if args.ticks>=398:assert report['melee_update_398_regression_passed'], 'TAS update398 melee recovery'
  if args.ticks>=406:assert report['health_clock_update_406_regression_passed'], 'TAS update406 NMI/reset ordering'
  if args.ticks>=410:assert report['partial_clearance_update_409_regression_passed'], 'TAS update409 partial generator clearance'
  if args.ticks>=417:assert report['walking_melee_update_417_regression_passed'], 'TAS update417 walking rearms melee'
  assert report['initial_movement_regression_passed'], 'TAS ghost-overlap movement regression'
  assert report['initial_health_regression_passed'], 'TAS passive-health regression'
  assert report['ghost_update_111_regression_passed'], 'TAS update 111 ghost contact regression'
  assert report['ghost_update_112_regression_passed'], 'TAS update 112 second ghost contact regression'
  assert report['terrain_corner_update_147_regression_passed'], 'TAS update 147 terrain corner regression'
  assert report['queued_door_update_153_regression_passed'], 'TAS update 153 queued-door movement regression'
  assert report['ghost_update_179_regression_passed'], 'TAS update 179 ghost contact regression'
  assert report['corner_update_193_regression_passed'], 'TAS update 193 diagonal corner-assistance regression'
  assert report['exit_update_212_regression_passed'], 'TAS update 212 exit approach/countdown regression'
  assert arrival is not None, 'TAS secret exit level load was not checked'
  if args.ticks>=322:assert report['movement_update_320_regression_passed'], 'TAS update 320 diagonal-to-cardinal fallback regression'
  if args.ticks>=394:assert report['generator_update_330_regression_passed'], 'TAS update 330 generator phase regression'
  if args.ticks>=329:assert report['movement_update_323_regression_passed'], 'TAS update 323 combined diagonal corner regression'
  if not args.allow_frame_overruns:
   assert report['continuation_missed_video_frames']==0, 'Continuation replay missed video frames'
   assert report['missed_video_frames']==0, 'TAS replay missed video frames'
 except Exception as error:
  # Scan-order assertions can stop before the normal comparison report.
  # Preserve the checked prefix and machine state for the next investigation.
  partial=dict(binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),tas_compat=True,
               error=repr(error),comparisons=locals().get('comparisons',[]),
               continuation=locals().get('continuation',[]))
  (out/'interrupted-comparison.json').write_text(json.dumps(partial,indent=2))
  if args.trace_actors or args.trace_actors_from is not None:(out/'actor-trace.json').write_text(json.dumps(locals().get('actor_trace',[])))
  if api:
   try:
    (out/'interrupted.sram').write_bytes(api.memory('SRAM',0,4096))
    (out/'interrupted.spi').write_bytes(api.memory('SPIRAM',0,131072))
    (out/'interrupted-regs.json').write_text(json.dumps(api.command('READ_REGS')))
   except Exception as capture_error:
    (out/'interrupted-capture-error.txt').write_text(repr(capture_error))
  raise
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':main()


