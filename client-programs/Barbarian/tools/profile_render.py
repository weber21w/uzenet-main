"""Matched actual-AVR render workloads and instruction-cycle profiles.

The debug API supplies controlled snapshots; no firmware instrumentation.
average_render_ms is a legacy alias for the all-evaluation mean. Use
average_composed_ms for calls that actually execute span composition; cached
backbuffer swaps and front-image retention have their own counters.
"""
from pathlib import Path
import argparse,bisect,collections,hashlib,json,re,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--rom-dir',type=Path,default=R/'default');p.add_argument('--output',type=Path,required=True);p.add_argument('--frames',type=int,default=20);p.add_argument('--no-profile',action='store_true');p.add_argument('--pure-render',action='store_true',help='Stop at the verified caller return address, excluding the following scheduler wait');p.add_argument('--modes',nargs='+',default=['moving','bloody','camera','wound'])
p.add_argument('--trace-audio-gaps',action='store_true',help='Break at real AudioRefill entries within each timed render, measuring queue-service spacing')
p.add_argument('--stack-canary',action='store_true',help='Check stack headroom below a guarded live-stack gap without firmware instrumentation')
p.add_argument('--changing-hud',action='store_true',help='Vary both health gauges, reset the pending-field counter at render entry, and verify both HUD buffers')
p.add_argument('--loop-sfx',action='store_true',help='Start both real effect lanes at real game sound calls, with looping decapitation/fire samples for render stress')
p.add_argument('--capture-evaluation',help='Capture instruction costs for one mode:index (for example poses:46), without resetting aggregate counters')
p.add_argument('--emulator',type=Path,default=(R.parent/'SFA2/default/cuzebox.exe' if sys.platform=='win32' else R/'build/network-emulator/cuzebox'))
a=p.parse_args();assert not a.trace_audio_gaps or a.pure_render
capture=None
if a.capture_evaluation:
 capture_mode,capture_index=a.capture_evaluation.rsplit(':',1);capture=(capture_mode,int(capture_index))
 assert capture_mode in a.modes and 2<=capture[1]<a.frames+2
out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
rom_name='BARBARIN.UZE' if (a.rom_dir/'BARBARIN.UZE').exists() else 'BARBCENS.UZE'
for n in (rom_name,'Barbarian.elf','Barbarian.sym'):shutil.copyfile(a.rom_dir/n,out/n)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(out/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
start=None
if sys.platform=='win32':
 start=subprocess.STARTUPINFO();start.dwFlags|=subprocess.STARTF_USESHOWWINDOW;start.wShowWindow=0
proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(out/'config.cfg'),'--api-port',str(port),str(out/rom_name)],cwd=out,startupinfo=start,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for i in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 symbols={v[-1]:int(v[0],16) for line in (out/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 syms=sorted((int(v[0],16),v[-1]) for line in (out/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3 and v[1] in ('t','T'))
 starts=[s[0] for s in syms]
 def read_samples():
  result=[];cmds=[f'READ_PROFILE {i} {min(48,32768-i)}' for i in range(0,32768,48)]
  for i in range(0,len(cmds),8):
   for response in api.commands(cmds[i:i+8]):result.extend(x for x in response['samples'] if x['hits'])
  return result
 def function_costs(samples):
  counts=collections.Counter()
  for s in samples:counts[syms[bisect.bisect_right(starts,s['pc']*2)-1][1]]+=s['cycles']
  total=sum(counts.values())
  return [dict(name=n,cycles=c,percent=c*100/total) for n,c in counts.most_common()]
 text=(R/'Barbarian.h').read_text();state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',text,re.S)[0]
 fields={};size=0
 for t,n in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
  count={'s8':1,'s16':2,'u16':2,'s32':4}[t];fields[n]=(size,count);size+=count
 def write(n,value,count=1):api.command(f'WRITE_MEM SRAM {symbols[n]&4095} '+' '.join(map(str,value.to_bytes(count,'little'))))
 def read(n,count=1):return int.from_bytes(api.memory('SRAM',symbols[n],count),'little')
 def audio_state():
  names=(('spiram_adpcm_sfx_active',2),('barbAudioRemaining',4),('audio_sfx_head',2),('audio_sfx_tail',2),
         ('audio_music_head',1),('audio_music_tail',1),('sidPackets',2),('sidLoops',2),('sidRemaining',2),('sidAheadHead',1),('sidAheadTail',1))
  return {n:read(n,c) for n,c in names if n in symbols}
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def fixture(**changes):
  values=dict(frame=1000,temps=1000,chrono=1000,partie=2,jeu=1,xA=12,xB=25,yFA=15,yFB=15,sens=6,vieA=12,vieB=12,lancerfin=1,chronometre=45,reftemps=1000,reftempsB=1000,xSPRt=400)
  values.update(changes);data=bytearray(size)
  for n,v in values.items():
   o,c=fields[n];data[o:o+c]=v.to_bytes(c,'little',signed=v<0)
  api.command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,data)))
 api.frames(600);write('barbFrontend',0);run('BarbarianTick');fixture(GOTOU=8,decorS=2);run('BarbarianReadInput')
 if a.loop_sfx:
  def start_effect(channel,sample):
   run('AudioPlay')
   for r,v in ((24,channel),(22,sample),(20,255)):api.command(f'WRITE_REG R{r} {v}')
   api.command('STEP_OUT');api.wait()
  run('BarbarianTick');fixture(GOTOU=16,randSeed=1234);start_effect(0,5)
  run('BarbarianTick')
  fixture(temps=100,reftemps=100,reftempsB=100,GOTOU=26,xA=12,xB=21,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
          Aoccupe=1,Boccupe=1,joueurA=68,joueurB=48,randSeed=1234,spriteA=5,spriteB=5,distance=9)
  start_effect(1,7);run('BarbarianReadInput')
  assert all(api.memory('SRAM',symbols['spiram_adpcm_sfx_active'],2)),'Effect lanes failed to start'
 tests=[];canary=None;stack_report=None
 for mode in a.modes:
  run('BarbarianRenderFrame');fixture();write('walkValid',0);write('camera',13)
  if a.stack_canary and canary is None:
   bottom=symbols['__bss_end']&65535;top=api.command('READ_REGS')['sp']-32
   assert top-bottom>=64,(bottom,top)
   canary=bytes((i*37+91)&255 for i in range(top-bottom))
   for at in range(0,len(canary),128):
    api.command(f'WRITE_MEM SRAM {(bottom+at)&4095} '+' '.join(map(str,canary[at:at+128])))
  api.command('SET_INPUT 0 0 1000');api.command('SET_INPUT 1 0 1000')
  api.command('PROFILE OFF');api.command('PROFILE CLEAR')
  times=[];snapshots=[];evaluations=[]
  for i in range(a.frames+2):
   if i:run('BarbarianRenderFrame')
   poses=(0,1,14,16,35,40)
   values=dict(frame=1100+i,temps=1100+i,xA=12+(0 if mode=='camera-only' else i%4),xB=25+(0 if mode=='camera-only' else i%4),joueurB=82 if mode in ('camera','camera-only') else 0,
       spriteA=poses[i%len(poses)] if mode=='poses' else 0,spriteB=poses[(i+3)%len(poses)] if mode=='poses' else 0,
       joueurA=69 if mode=='wound' else 0,sangA=1 if mode=='wound' else 0,reftemps=1100+i-2*(i%12))
   if mode=='decap':values.update(joueurB=80,spriteB=54,gnome=1,xGNOME=20,numerognome=2,xSPRt=150,ySPRt=160,numerotete=3)
   if a.changing_hud:values.update(vieA=12-i%10,vieB=12-(i+4)%10)
   fixture(**values)
   if mode in ('camera','camera-only','camera-live'):write('camera',i%28)
   write('bladeLevel',0x303 if mode=='bloody' else 0,2)
   write('bloodFrame',255)
   # Isolate drawing from events generated by the debugger's intervening tick.
   # Combat blood is a separate workload, not an accidental wound fixture.
   if mode=='wound':write('bloodVersion',i+1);write('bloodVictim',0);write('bloodEffect',2)
   else:
    for n in ('bloodVersion','bloodVictim','bloodEffect'):write(n,0)
    write('bloodDrawn',0,2)
   snapshots.append({n:read(n,c) for n,c in [('camera',1),('composeCamera',2),('bloodVersion',1),('bloodDrawn',2),('composeEnding',2),('endingWanted',1)]})
   if a.changing_hud:write('vsync_counter',0,2)
   hud_before={n:read(n) for n in ('barbHudShown','barbHudPhase','barbHudDeferred') if n in symbols}
   presentations_before=read('barbPresentations',2);retained_before=read('barbRetained',2)
   phase_before=read('sync_phase')
   audio_before=audio_state()
   registers=api.command('READ_REGS');begin=registers['cycle']
   if a.pure_render:
    return_pc=int.from_bytes(api.memory('SRAM',registers['sp']+1,2),'big')
    program=(out/rom_name).read_bytes()
    site=program[512+return_pc*2-4:512+return_pc*2]
    absolute=len(site)==4 and int.from_bytes(site[:2],'little')==0x940e and int.from_bytes(site[2:],'little')==symbols['BarbarianRenderFrame']//2
    short=int.from_bytes(site[-2:],'little');delta=short&4095
    if delta&2048:delta-=4096
    relative=(short&61440)==53248 and return_pc+delta==symbols['BarbarianRenderFrame']//2
    assert absolute or relative,('Unverified render return',return_pc,site.hex())
   # Even without a bulk PC dump, count actual ComposeSpan entry hits. A
   # presentation can swap to an already-correct back buffer without drawing.
   # Keep instruction counts in the same window as the timed render. Leaving
   # this enabled between calls also counts the next scheduler/audio wait.
   if i>=2:api.command('PROFILE ON')
   spans_before=api.command(f'READ_PROFILE {symbols["ComposeSpan"]//2} 1')['samples'][0]['hits'] if i>=2 else 0
   profile_before={s['pc']:s for s in read_samples()} if capture==(mode,i) else None
   audio_entries=[]
   if a.trace_audio_gaps:api.command(f'BREAK SET {symbols["AudioRefill"]//2}')
   if a.pure_render:
    api.command('STEP_INTO');api.command(f'RUN_TO {return_pc}');api.wait()
    if a.trace_audio_gaps:
     while (stop:=api.command('READ_REGS'))['pc']&32767!=return_pc:
      assert stop['pc']&32767==symbols['AudioRefill']//2,('Unexpected service breakpoint',stop)
      assert not audio_entries or stop['cycle']-begin>audio_entries[-1],'Audio breakpoint did not advance'
      audio_entries.append(stop['cycle']-begin)
      # A permanent breakpoint must be disabled while stepping past it.
      # RUN_TO otherwise re-arms the same stop before the async step executes.
      api.command(f'BREAK CLEAR {symbols["AudioRefill"]//2}')
      api.command('STEP_INTO');api.wait()
      api.command(f'BREAK SET {symbols["AudioRefill"]//2}')
      api.command(f'RUN_TO {return_pc}');api.wait()
     api.command(f'BREAK CLEAR {symbols["AudioRefill"]//2}')
   else:run('BarbarianReadInput')
   if i>=2:api.command('PROFILE OFF')
   end_registers=api.command('READ_REGS');end=end_registers['cycle']
   presented=(read('barbPresentations',2)-presentations_before)&65535
   retained=(read('barbRetained',2)-retained_before)&65535
   assert presented+retained==1,(mode,i,presented,retained)
   hud_after={n:read(n) for n in ('barbHudShown','barbHudPhase','barbHudDeferred') if n in symbols}
   if a.changing_hud:
    shown=hud_after['barbHudShown'];assert shown!=255
    band=bytearray(80);band[2:26]=bytes([0x77])*24;band[54:78]=bytes([0x77])*24
    band[2:2+(shown&15)*2]=bytes([0x33])*((shown&15)*2)
    band[78-(shown>>4)*2:78]=bytes([0x33])*((shown>>4)*2)
    responses=api.commands([f'READ_MEM SPIRAM {bank+y*107+13} 80' for bank in (0,13696) for y in range(3)])
    assert all(bytes(v['values'])==band for v in responses),('HUD buffers',mode,i,shown)
   if i>=2:
    span_calls=api.command(f'READ_PROFILE {symbols["ComposeSpan"]//2} 1')['samples'][0]['hits']-spans_before
    times.append(end-begin)
    gaps=[b-a for a,b in zip([0]+audio_entries,audio_entries+[end-begin])] if a.trace_audio_gaps else []
    evaluations.append(dict(index=i,cycles=end-begin,presented=presented,retained=retained,
     compose_span_calls=span_calls,hud_before=hud_before,hud_after=hud_after,pending_fields_after=read('vsync_counter',2),
     start_raster_pulse=registers['row_pulse'],end_raster_pulse=end_registers['row_pulse'],
     start_sync_phase=phase_before,end_sync_phase=read('sync_phase'),
     audio_before=audio_before,audio_after=audio_state(),
     audio_service_offsets_cycles=audio_entries,maximum_audio_service_gap_ms=max(gaps)/28636.36 if gaps else None,
     sprites=list(api.memory('SRAM',symbols['spr'],read('nextSprite')*6))))
    if profile_before is not None:
     delta=[]
     for s in read_samples():
      b=profile_before.get(s['pc'],dict(hits=0,cycles=0))
      v=dict(pc=s['pc'],hits=s['hits']-b['hits'],cycles=s['cycles']-b['cycles'])
      assert v['hits']>=0 and v['cycles']>=0
      if v['hits']:delta.append(v)
     assert sum(s['cycles'] for s in delta)==end-begin,'Instruction window differs from timed render'
     evaluations[-1]['instruction_functions']=function_costs(delta)
     evaluations[-1]['instruction_cycles']=sum(s['cycles'] for s in delta)
  api.command('PROFILE OFF');samples=[]
  if not a.no_profile:
   samples=read_samples()
  fresh=[v['cycles'] for v in evaluations if v['presented']];retained_times=[v['cycles'] for v in evaluations if v['retained']]
  composed=[v['cycles'] for v in evaluations if v['compose_span_calls']]
  swaps=[v['cycles'] for v in evaluations if v['presented'] and not v['compose_span_calls']]
  row=dict(mode=mode,endpoint='render-return' if a.pure_render else 'next-input',profile_window='timed-call-only',snapshots=snapshots,render_cycles=times,average_render_ms=sum(times)/len(times)/28636.36,
   average_evaluation_ms=sum(times)/len(times)/28636.36,average_fresh_ms=sum(fresh)/len(fresh)/28636.36 if fresh else None,
   max_fresh_ms=max(fresh)/28636.36 if fresh else None,
   average_retained_ms=sum(retained_times)/len(retained_times)/28636.36 if retained_times else None,
   average_composed_ms=sum(composed)/len(composed)/28636.36 if composed else None,
   max_composed_ms=max(composed)/28636.36 if composed else None,
   average_cached_swap_ms=sum(swaps)/len(swaps)/28636.36 if swaps else None,
   composed_frames=len(composed),cached_swap_frames=len(swaps),
   composed_over_20ms=sum(v>572727.2 for v in composed),
   maximum_audio_service_gap_ms=max(v['maximum_audio_service_gap_ms'] for v in evaluations) if a.trace_audio_gaps else None,
   presented_frames=len(fresh),retained_frames=len(retained_times),evaluations=evaluations,
   max_render_ms=max(times)/28636.36,functions=function_costs(samples),samples=samples)
  row['audio_underruns']=dict(music=read('audio_music_underruns'),effects=list(api.memory('SRAM',symbols['audio_sfx_underruns'],2)))
  entry_names=[n for n in ('SidRead','SidRender','SidDiskRead','disk_readp','AudioBusWait','AudioRefill','walk_video',
                          'SpiRamReadInto','SpiRamWriteFrom','spiramri_loop','spiramwf_loop',
                          'BarbGraphicsRead','BarbGraphicsWrite','BarbGraphicsReadByte','BarbGraphicsWriteByte') if n in symbols]
  entry_results=[]
  for i in range(0,len(entry_names),8):
   entry_results.extend(api.commands([f'READ_PROFILE {symbols[n]//2} 1' for n in entry_names[i:i+8]]))
  row['function_entry_hits']={n:r['samples'][0]['hits'] for n,r in zip(entry_names,entry_results)}
  hits=row['function_entry_hits']
  row['foreground_spi']={key:hits[name] for key,name in (('read_bytes','spiramri_loop'),('write_bytes','spiramwf_loop'),
                           ('read_transactions','SpiRamReadInto'),('write_transactions','SpiRamWriteFrom'))}
  if 'BarbGraphicsReadByte' in symbols:
   for key,name in (('read_bytes','BarbGraphicsReadByte'),('write_bytes','BarbGraphicsWriteByte'),
                    ('read_transactions','BarbGraphicsRead'),('write_transactions','BarbGraphicsWrite')):
    row['foreground_spi'][key]+=hits[name]
  if a.stack_canary:
   actual=api.memory('SRAM',bottom,len(canary))
   clearance=next((i for i,(x,y) in enumerate(zip(actual,canary)) if x!=y),len(canary))
   assert clearance>=64,('Stack guard',mode,clearance)
   stack_report=dict(observed_stack_clearance=clearance,guard_bytes=64,static_end=bottom,canary_top=top)
  tests.append(row);(out/'results.json').write_text(json.dumps(dict(rom_sha256=hashlib.sha256((out/rom_name).read_bytes()).hexdigest(),loop_sfx=a.loop_sfx,changing_hud=a.changing_hud,stack=stack_report,tests=tests),indent=2)+'\n')
  print(mode,dict(evaluation_ms=row['average_evaluation_ms'],composed_ms=row['average_composed_ms'],composed=len(composed),cached_swaps=len(swaps),retained=len(retained_times)),row['functions'][:12],flush=True)
finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
