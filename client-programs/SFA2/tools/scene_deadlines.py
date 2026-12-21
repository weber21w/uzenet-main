"""Zero-byte breakpoint tracing of scene phases and actual raster deadlines."""
import collections,hashlib,json,os

def capture_renderer(api,sym):
 # Symbol-sized globals make fixtures independent of linker SRAM placement.
 names={'back':1,'line':1,'camera':1,'row_shift':2,'scene_background':4,
  'current':10,'actors':16,'history':20,'history_graphics':8,'bounds_ids':4,
  'bounds':1536,'dirty_actor':2,'dirty_effect':2,'effects':12,'effect_history':24,
  'history_camera':2,'base_scroll':1,'old_base_scroll':1,'super_bg':1,'history_bg':2,
  'banner':1,'history_banner':2,'banner_slide':1,'history_slide':2,'repaint_part':1,
  'walk_vertical_flip':2,'walk_first_actor':1,'dirty_top':1,'dirty_bottom':1,
  'frame_ids':4,'frame_cache':28,'cached_ids':4,'x':2,'left':2,'actions':2}
 raw=api.memory('SRAM',0,4096)
 return {n:raw[sym[n]&4095:(sym[n]&4095)+size].hex() for n,size in names.items()}
def trace(api,sym,out,tag,fields=240,hook=None):
 names=('scene_begin','scene_poses_done','walk_presented','walk_video')
 pcs={sym[n]//2:n for n in names}
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def cycle():return api.command('READ_REGS')['cycle']
 start=cycle();scene=None;done=[];misses=[];field=0;last_present=None;last_cycle=None;events=0
 capture=set()
 if os.environ.get('SFA2_CAPTURE_SCENES'):
  previous=json.loads((out/f'scene-deadlines-{tag.split("-")[0]}-rows.json').read_text())
  capture={i for i,s in sorted(enumerate(previous['scenes']),key=lambda x:x[1]['elapsed_ms'],reverse=True)[:3]}
 api.command('SET_INPUT 0 128 120')
 for pc in pcs:api.command(f'BREAK SET {pc}')
 try:
  while field<fields:
   events+=1
   assert events<fields*10,'Trace did not advance through raster deadlines'
   pc=api.command('READ_REGS')['pc']&0x7fff
   if pc in pcs:api.command(f'BREAK CLEAR {pc}')
   api.command('STEP_INTO');api.wait()
   if pc in pcs:api.command(f'BREAK SET {pc}')
   api.command('RESUME');api.wait();regs=api.command('READ_REGS')
   event=pcs[regs['pc']&0x7fff];now=(regs['cycle']-start)&0xffffffff
   if event=='scene_begin':scene=dict(start=now,phase='logic/poses',raster_crossings=0,simulation_start=read('walk_scene_tick',2))
   elif event=='scene_poses_done' and scene:
    if hook:scene.update(hook(event) or {})
    scene.update(poses_done=now,phase='drawing',poses=list(api.memory('SRAM',sym['frame_ids'],4)),dirty_top=read('dirty_top'),dirty_bottom=read('dirty_bottom'))
    if 'hud_defer' in sym:scene.update(hud_deferred=read('hud_defer'),work_skips=read('work_skips'),simulation_ticks=(read('walk_scene_tick',2)-scene['simulation_start'])&65535)
    if len(done) in capture:scene['renderer']=capture_renderer(api,sym)
   elif event=='walk_presented' and scene:
    if hook:hook(event)
    scene.update(end=now,elapsed_ms=(now-scene['start'])/28636.36,logic_poses_ms=(scene.get('poses_done',now)-scene['start'])/28636.36)
    done.append(scene);scene=None
   elif event=='walk_video':
    assert read('render_lines_count')==118 and not read('walk_busy')
    if last_cycle is not None:assert now-last_cycle==476840
    last_cycle=now
    count=read('walk_presentations',2)
    if last_present is not None and count==last_present:
     misses.append(dict(field=field,cycle=now,phase=scene['phase'] if scene else 'between scenes',line=read('line'),dirty_bottom=read('dirty_bottom'),scene_age_ms=(now-scene['start'])/28636.36 if scene else None))
    if scene:scene['raster_crossings']+=1
    last_present=count;field+=1
    if field==120:api.command('SET_INPUT 0 4 120')
 finally:
  for pc in pcs:api.command(f'BREAK CLEAR {pc}')
 assert done
 times=sorted(x['elapsed_ms'] for x in done)
 longest=streak=0;previous=-2
 for miss in misses:
  streak=streak+1 if miss['field']==previous+1 else 1;previous=miss['field'];longest=max(longest,streak)
 report=dict(passed=True,rom_sha256=hashlib.sha256((out/'SFA2.uze').read_bytes()).hexdigest(),fields=field,completed_scenes=len(done),repeated_rasters=len(misses),max_consecutive_repeats=longest,miss_phases=dict(collections.Counter(x['phase'] for x in misses)),scene_ms=dict(median=times[len(times)//2],p95=times[int((len(times)-1)*.95)],maximum=times[-1]),scenes=done,misses=misses)
 (out/f'scene-deadlines-{tag}.json').write_text(json.dumps(report,indent=2))
 print({k:v for k,v in report.items() if k not in ('scenes','misses')},flush=True)
 return report


