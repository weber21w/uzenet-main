"""Run an explicit release validation matrix against one immutable single-file ROM.

Each case uses a separate SD root. Reports from another ROM or an earlier
checker revision cannot satisfy --resume. This does not assert retail parity.
"""
import argparse,concurrent.futures,hashlib,json,os,subprocess,sys,threading
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
MATRIX=[
 [('snapshot',['--feature','snapshot']),('native',['--native-only']),('round-audio',['--rounds-only']),('frontend',['--frontend-only']),('palette',['--palette-only']),('controls-idle',['--feature','port_controls_idle']),('run',['--native-only','--native-case','run']),('run-audio',['--feature','run_audio']),('jump-audio',['--feature','jump_audio']),('cadence',['--feature','cadence']),('input-timing',['--input-timing-only']),('native-world',['--native-world-only'])],
 [('damage-freeze',['--native-only','--native-case','damage']),('cyrax-body',['--feature','cyrax_body']),('cyrax-body-interrupts',['--feature','cyrax_body_interrupts']),('cyrax',['--feature','cyrax']),('net',['--feature','net']),('cooldowns',['--feature','cooldowns']),('robot-air',['--feature','robot_air_all']),('cyrax-air-protected',['--feature','cyrax_air_protected']),('bike-interrupts',['--feature','bike_interrupts']),('combos',['--combos-only']),('corner-juggle',['--corner-juggle-only']),('throws',['--throws-only']),('leg-edges',['--native-only','--native-case','leg-edges'])],
 [('render',['--native-only','--native-case','render']),('timer-pixels',['--feature','timer_pixels']),('clone-edges',['--native-only','--native-case','clone-edges']),('clone',['--native-only','--native-case','clone']),('clone-view',['--feature','clone_view']),('bomb-view',['--feature','bomb_view']),('casts',['--casts-only']),('presentation',['--native-only','--native-case','presentation']),('swipe',['--feature','swipe_stack']),('ken-cancels',['--native-only','--native-case','ken'])]
]
MATRIX[2].extend([('forming',['--feature','forming']),('forming-motion',['--feature','forming_motion']),('projectile-clipping',['--native-only','--native-case','projectile-clipping']),('sky-ice-pixels',['--native-only','--native-case','sky-ice-pixels'])])
MATRIX[2].append(('actor-clipping',['--feature','actor_clipping']))
MATRIX[2].append(('render-roster',['--feature','render_roster']))
MATRIX[0].append(('pause-pixels',['--feature','pause_pixels']))
MATRIX[0].extend([('landing-audio',['--feature','landing_audio']),('flip-audio',['--feature','flip_audio'])])
MATRIX[0].extend([('quick-audio',['--feature','quick_audio']),('quick-audio-dual',['--feature','quick_audio_dual']),('normal-data',['--native-only','--native-case','rules'])])
MATRIX[2].append(('blood-pixels',['--feature','blood_pixels']))
MATRIX[0].append(('quick-priority',['--feature','quick_priority']))
MATRIX[0].append(('cpu-combos',['--feature','cpu_combos']))
MATRIX[0].append(('hsync-audio',['--feature','hsync_audio']))
MATRIX[0].extend([('cpu-plan',['--feature','cpu_plan']),('air-quick-audio',['--feature','air_quick_audio']),('air-quick-dual',['--feature','air_quick_dual'])])
MATRIX[2].append(('world',['--world-only']))
MATRIX[2].append(('freeze-blast',['--feature','freeze_blast']))
MATRIX[0].append(('freeze-pause',['--feature','freeze_pause']))
MATRIX[0].append(('freeze-cadence',['--feature','freeze_cadence']))
MATRIX[0].extend([('music-loops',['--feature','music_loops']),('audio-service',['--feature','audio_service'])])
MATRIX[1].extend([('wasted-release',['--feature','wasted_release']),('wasted-air',['--feature','wasted_air'])])
MATRIX[2].append(('voice-storage',['--feature','voice_storage']))
MATRIX[0].append(('natural-matches',['--feature','natural_matches']))
def runtime_checker(path):
 # Instruction models and source tests run separately. Editing an unrelated
 # model fixture does not invalidate an actual full-emulator gameplay run.
 name=Path(path).name
 return not (name.endswith('_avr.py') or name.startswith(('test_','check_release')) or name in ('check_model_rules.py','check_hsync_mixer.py','check_audio_resampling.py'))
def case_checker(path,options):
 # check_port imports this module only for this switch. Its CPU fixture is
 # not a dependency of the other emulator modes (or their recorded results).
 name=Path(path).name
 if not runtime_checker(path):return False
 if name=='check_natural_matches.py':return options==['--feature','natural_matches']
 if name in ('check_wasted_release.py','check_wasted_air.py','check_voice_storage.py','check_music_loops.py','check_audio_service.py'):return options==['--feature',name[6:-3]]
 if name=='check_frame_tail_storage.py':return options in (['--feature','voice_storage'],['--feature','frame_tail_storage'])
 if name=='check_palette.py':return '--palette-only' in options
 if name=='check_bomb_view.py':return options==['--feature','bomb_view']
 if name=='check_pause_pixels.py':return options==['--feature','pause_pixels']
 if name=='check_actor_clipping.py':return options==['--feature','actor_clipping']
 if name=='check_projectile_clipping.py':return '--native-case' in options and options[options.index('--native-case')+1]=='projectile-clipping'
 if name=='check_corner_juggle.py':return '--corner-juggle-only' in options
 if name=='check_render_roster.py':return options==['--feature','render_roster']
 if name=='check_render.py':return options==['--feature','render_roster'] or ('--native-case' in options and options[options.index('--native-case')+1] in ('render','presentation'))
 if name=='check_legs.py':return '--native-case' in options and options[options.index('--native-case')+1] in ('leg','leg-edges','leg-ko')
 if name in ('check_throws.py','check_throw_phases.py'):return '--throws-only' in options
 if name=='check_run_audio.py':return options==['--feature','run_audio']
 if name=='check_jump_audio.py':return options==['--feature','jump_audio']
 if name=='check_landing_audio.py':return options==['--feature','landing_audio']
 if name in ('check_forming.py','check_forming_motion.py'):return options==['--feature',name[6:-3]]
 if name=='check_flip_audio.py':return options==['--feature','flip_audio']
 if name in ('check_quick_audio.py','check_quick_audio_dual.py'):return options==['--feature',name[6:-3]]
 if name=='check_normal_data.py':return '--native-case' in options and options[options.index('--native-case')+1]=='rules'
 if name=='check_blood_pixels.py':return options==['--feature','blood_pixels']
 if name=='check_quick_priority.py':return options==['--feature','quick_priority']
 if name=='check_cpu_combos.py':return options==['--feature','cpu_combos']
 if name=='check_hsync_audio.py':return options==['--feature','hsync_audio']
 if name in ('check_cpu_plan.py','check_air_quick_audio.py','check_air_quick_dual.py'):return options==['--feature',name[6:-3]]
 if name in ('check_input_run.py','check_port_controls_idle.py'):return '--input-run-only' in options or options==['--feature','port_controls_idle']
 return True
def main():
 p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);p.add_argument('--lane',type=int,choices=range(3));p.add_argument('--case',choices=[name for lane in MATRIX for name,_ in lane]);p.add_argument('--exclude-case',action='append',default=[],choices=[name for lane in MATRIX for name,_ in lane]);p.add_argument('--resume',action='store_true');p.add_argument('--jobs',type=int,default=4,choices=range(1,9));p.add_argument('--throws-jobs',type=int,default=4,choices=range(1,9));a=p.parse_args();out=a.candidate.resolve()
 sha=hashlib.sha256((out/'UMK3.UZE').read_bytes()).hexdigest()
 check_sources={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted((ROOT/'tools').glob('*.py')) if runtime_checker(p)}
 logs=out/'validation-logs';logs.mkdir(exist_ok=True)
 def scenario_for(name,options):
  return dict(name=name,options=options,checker_sources={p:v for p,v in check_sources.items() if case_checker(p,options)})
 def reusable(report,scenario):
  if not (a.resume and report.exists()):return None
  old=json.loads(report.read_text());old_scenario=old.get('release_scenario',{}).copy()
  if 'checker_sources' in old_scenario:old_scenario['checker_sources']={p:v for p,v in old_scenario['checker_sources'].items() if case_checker(p,scenario['options'])}
  return old if old.get('passed') is True and old.get('uze_sha256')==sha and old_scenario==scenario else None
 def run_case(name,options):
  report=out/(name+'-checks.json')
  report.unlink(missing_ok=True)
  command=[sys.executable,'-u',str(ROOT/'tools/check_port.py'),'--stack-probe',*options,'--rom',str(out/'UMK3.UZE'),'--symbols',str(out/'MK.sym'),'--report',str(report),'--run-dir',str(ROOT/'build'/('release-'+out.name+'-'+name))]
  with (logs/(name+'.log')).open('w') as log:
   r=subprocess.run(command,cwd=ROOT,env={**os.environ,'UMK3_CHECK_ASSETS':str(out)},stdout=log,stderr=subprocess.STDOUT)
  assert r.returncode==0,('release case failed',name,str(logs/(name+'.log')))
  d=json.loads(report.read_text());assert d.get('passed') is True and d.get('uze_sha256')==sha,name
  return d
 def saved_part(name,options):
  report=out/(name+'-checks.json');scenario=scenario_for(name,options)
  d=reusable(report,scenario)
  if d is None:
   d=run_case(name,options);d['release_scenario']=scenario
   report.write_text(json.dumps(d,indent=2)+'\n')
   print('Passed validation part:',name,flush=True)
  else:print('Reused current validated part:',name,flush=True)
  return d
 def combine_safety(parts):
  d=parts[0].copy()
  for key in ('stack_guard_planted','stack_guard_ok','stack_reserve_ok'):
   d[key]=all(part[key] for part in parts);assert d[key],key
  assert all(part['stack_guard_bytes']==16 for part in parts)
  for key in ('audio_underflows','missed_video_deadlines','input_queue_overruns'):
   if all(key in p for p in parts):d[key]=max(p[key] for p in parts)
  if all('minimum_sp' in p.get('stack_probe',{}) for p in parts):
   d['stack_probe']=min((p['stack_probe'] for p in parts),key=lambda p:p['minimum_sp'])
  return d
 def native_parts():
  fighters=(1,2,3,5,6,4,7,8)
  def shard(f):
   name='native-fighter-'+str(f);options=['--native-only','--native-fighter',str(f)]
   return name,options,saved_part(name,options)
  with concurrent.futures.ThreadPoolExecutor(a.throws_jobs) as pool:parts=list(pool.map(shard,fighters))
  d=combine_safety([p for _,_,p in parts]);cases=[];shared=None
  for fighter,(name,options,part) in zip(fighters,parts):
   rows=part['native']['cases'];own=[r for r in rows if r.get('fighter')==fighter];extra=[r for r in rows if 'fighter' not in r]
   assert len(own)==60 and extra==[dict(test='offscreen launch clips and restores actor pixels')],('Incomplete native shard',fighter)
   if shared is None:shared=extra
   else:assert shared==extra
   cases.extend(own)
  d['native']=dict(passed=True,cases=cases+shared)
  d['native_shards']=[dict(fighter=f,report=name+'-checks.json',options=options) for f,(name,options,_) in zip(fighters,parts)]
  return d
 def robot_parts():
  definitions=[('cyrax','cyrax_air'),('smoke','smoke_air'),('recovery','robot_recovery')]
  def shard(item):
   name,feature=item;label='robot-air-'+name;options=['--feature',feature]
   return name,label,options,saved_part(label,options)
  with concurrent.futures.ThreadPoolExecutor(a.throws_jobs) as pool:parts=list(pool.map(shard,definitions))
  d=combine_safety([p for _,_,_,p in parts]);features={name:p['feature'] for name,_,_,p in parts}
  for name in ('cyrax','smoke'):
   rows=features[name]['cases'];assert len(rows)==64
   assert [(r['victim'],r['player'],r['mirror'],r['first']) for r in rows]==[(f,p,m,first) for f in (1,2,3,5,6,4,7,8) for p in (0,1) for m in (False,True) for first in (p,1-p)]
  assert features['recovery']['passed'] and features['recovery']['cases']
  d['feature']=dict(passed=True,cases=[r for feature in features.values() for r in feature['cases']],**features)
  d['robot_air_shards']=[dict(component=name,report=label+'-checks.json',options=options) for name,label,options,_ in parts]
  return d
 def throws():
  # Each phase fixture resets the fighters before a pairing. Shard that
  # Cartesian product by attacker; execute the shared pad/pixel/KO checks
  # once, after fighter 1, exactly as in the unsharded suite.
  fighters=(1,2,3,5,6,4,7,8)
  def shard(f):
   name='throws-fighter-'+str(f)
   options=['--throws-only','--native-fighter',str(f)]
   if f!=1:options+=['--throw-case','release' if f==4 else 'phases']
   report=out/(name+'-checks.json');scenario=scenario_for(name,options)
   d=reusable(report,scenario)
   if d is not None:
    print('Reused current validated throw shard:',f,flush=True)
    return name,options,d
   d=run_case(name,options);d['release_scenario']=scenario
   report.write_text(json.dumps(d,indent=2)+'\n')
   print('Passed throw shard:',f,flush=True)
   return name,options,d
  with concurrent.futures.ThreadPoolExecutor(a.throws_jobs) as pool:parts=list(pool.map(shard,fighters))
  d=parts[0][2].copy();d['throws']=dict(passed=True,cases=[c for _,_,part in parts for c in part['throws']['cases']])
  # The full, 119-field Cyrax copy/flight matrix is its own release case.
  # Its ordinary paired-row loop is intentionally skipped (it is not how
  # this throw works). Here we add its direction and wall-release checks.
  body_report='cyrax-body-checks.json';body=json.loads((out/body_report).read_text())
  assert body.get('passed') is True and body.get('uze_sha256')==sha and body['stack_guard_ok'] and body['stack_reserve_ok']
  d['cyrax_body_trace_report']=body_report
  d['throw_shards']=[dict(fighter=f,report=name+'-checks.json',options=options) for f,(name,options,_) in zip(fighters,parts)]
  for key in ('stack_guard_planted','stack_guard_ok','stack_reserve_ok'):
   d[key]=all(part[key] for _,_,part in parts)
   assert d[key],('Throw shard guard failed',key)
  assert all(part['stack_guard_bytes']==16 for _,_,part in parts)
  for key in ('audio_underflows','missed_video_deadlines'):
   if key in d:d[key]=max(part.get(key,0) for _,_,part in parts)
  return d
 def lane(entries):
  results=[]
  for name,options in entries:
   report=out/(name+'-checks.json');scenario=scenario_for(name,options)
   if reusable(report,scenario) is not None:
    results.append(name);print('Reused current validated case:',name,flush=True);continue
   print('Running',name,flush=True)
   if name=='native' and a.throws_jobs>1:d=native_parts()
   elif name=='robot-air' and a.throws_jobs>1:d=robot_parts()
   elif name=='throws' and a.throws_jobs>1:d=throws()
   else:d=run_case(name,options)
   d['release_scenario']=scenario;report.write_text(json.dumps(d,indent=2)+'\n');results.append(name);print('Passed',name,flush=True)
  return results
 lanes=[a.lane] if a.lane is not None else list(range(3))
 entries=[entry for n in lanes for entry in MATRIX[n]]
 if a.case:entries=[entry for entry in entries if entry[0]==a.case]
 entries=[entry for entry in entries if entry[0] not in a.exclude_case]
 assert entries,'No scenario matches the selected lane/case'
 priority={'swipe':0,'native':1,'robot-air':2,'cyrax-body':3}
 entries.sort(key=lambda e:priority.get(e[0],4))
 stopped=threading.Event()
 def job(entry):
  if stopped.is_set():return []
  try:return lane([entry])
  except BaseException:stopped.set();raise
 with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:results=list(pool.map(job,entries))
 print(json.dumps(dict(passed=True,uze_sha256=sha,scenarios=[n for r in results for n in r])),flush=True)
if __name__=='__main__':main()
