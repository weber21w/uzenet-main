"""Play the CPU opponents against scripted pads and compare their decisions with
native-boss-cpu-{goro,shang}.json and native-regular-cpu.json."""
import hashlib,json,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'cpu-behaviour';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for s,d in [(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe'),(O/'MORTALK1.UZE',D/'MORTALK1.UZE')]:copy_fixture(s,d)
report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
NAMES='action,stance,x,player_x,morph,player_action,player_stance,hits,video'.split(',')
def play(roster,modes,fields):
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup_info(),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);api=None;out={}
 try:
  for _ in range(125):
   try:api=Api(port,False);break
   except OSError:time.sleep(.2)
  assert api
  def put(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
  def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
  run('mk_front_ready');put('mk_fighter',[1,roster]);put('mk_game_mode',[1]);put('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym)
  put('mk_game_mode',[0]);put('mk_ladder_match',[{7:10,8:11}.get(roster,1)]);put('mk_difficulty',[1])
  guard=sym['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*32))
  for mode in modes:
   api.command('CLEAR_INPUT 0');run('mk_simulated')
   for n in ('mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_launch_height','launch_velocity','mk_stun','mk_projectile'):put(n,[0,0])
   put('mk_round_state',[0]);put('mk_x',[5,105]);trace=[]
   for t in range(fields):
    if t%60==0:put('mk_damage',[0]*4);put('mk_timer',[99]);put('mk_round_wins',[0,0])
    # SET_INPUT counts video frames, up to three per simulated field here.
    key,period,hold={'idle':(0,50,0),'duck':(32,50,400),'jab':(1,24,3)}[mode]
    if t%period==0:
     api.command('CLEAR_INPUT 0')
     if key:api.command(f'SET_INPUT 0 {key} {hold}')
    run('mk_simulated');m=api.memory('SRAM',0,4096);g=lambda n,i=0:m[(sym[n]&4095)+i]
    trace.append([g('mk_action',1),g('mk_stance',1),g('mk_x',1),g('mk_x'),g('mk_morph',1),g('mk_action'),g('mk_stance'),g('mk_hits',2),g('walk_error')|g('walk_missed')|g('mk_audio_underflows')])
    assert g('mk_roster',1)==roster and not trace[-1][-1],(roster,mode,t,trace[-1])
   assert api.memory('SRAM',guard,32)==bytes([165])*32,('stack guard',roster,mode)
   out[mode]=trace
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 return out
def starts(T):
 """(field, action, distance) as each CPU action begins."""
 return [(t,T[t][0],abs(T[t-1][2]-T[t-1][3])) for t in range(1,len(T)) if T[t][0] and T[t][0]!=T[t-1][0]]
def note(roster,mode,s):report['cases'].append(dict(roster=roster,mode=mode,starts=s));print(roster,mode,len(s),flush=True)
try:
 # Actions: 1 punch, 2 kick, 3 hit, 4 fall, 5 uppercut, 6 sweep, 7 crouch kick,
 # 10 throw/grab, 11 shot, 12 rush, 13 extra/leap, 16 roundhouse, 18 spear pull.
 for roster in (1,4):
  for mode,T in play(roster,('idle','duck'),1100).items():
   s=starts(T);note(roster,mode,s);assert all(r[1]!=4 for r in T),('native CPU never jumps',roster,mode)
   own=[v for v in s if v[1] not in(3,4,17)];kinds={v[1] for v in own}
   # Native ordinary fighters start 8..17 attacks in 1100 fields.
   assert 7<=len(own)<=18 and 5 not in kinds,(roster,mode,own)
   assert all(v[2]<=29 for v in own if v[1] not in(11,12,13,18)),('attack distance',roster,mode,own)
   near=[v[1] for v in own if v[1] in(1,2,6,7,10,16)]
   if mode=='idle':assert 7 not in kinds and len({1,2,6,16}&kinds)>=3 and .2<=near.count(1)/len(near)<=.7,(roster,near)
   else:
    # A crouching target sees crouch kicks, or a jab into a throw, only.
    low=[v for v in own if T[v[0]-1][6]&1];assert {v[1] for v in low}<={1,7,10,11,12,13,18} and 7 in kinds and 10 in kinds,(roster,low)
 for mode,T in play(7,('idle','duck','jab'),1100).items():
  s=starts(T);note(7,mode,s);own=[v for v in s if v[1] not in(3,4)]
  # Native counts over the same 1100 fields, give or take one.
  low,high={'idle':(5,9),'duck':(6,7),'jab':(4,7)}[mode];# The jab count moves by up to three with the jabs' phase against the CPU clock.
  assert low-1<=len(own)<=high+1+(mode=='jab'),(mode,own)
  assert all(v[2]>=58 if v[1]==11 else v[2]<=39 for v in own),('Goro distance',mode,own)
  if mode=='duck':assert not [v for v in own if v[1] in(1,2) and T[v[0]-1][6]&1],('Goro strikes a ducker',own)
  if mode=='jab':
   gap=max(b[0]-a[0] for a,b in zip(own,own[1:]));report['longest_goro_pause']=gap;assert gap<=200,('jab lock',gap)
 T=play(8,('idle',),2200)['idle'];note(8,'idle',starts(T))
 change=[t for t in range(1,len(T)) if T[t][4]!=T[t-1][4]];spans=[[T[a][4],b-a] for a,b in zip(change,change[1:])];report['shang_spans']=spans
 assert len(spans)>=3 and all(200<=n<=800 if morphed else 70<=n<=230 for morphed,n in spans),spans
 report['passed']=True
finally:
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'cpu-behaviour-checks.json').write_text(json.dumps(report))
print('passed',report['longest_goro_pause'],report['shang_spans'])
